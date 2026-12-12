/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2022 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <algorithm>  // port 630: std::min
#include <rex/cvar.h>
#include <rex/filesystem/read_filter.h>  // port 630
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/math.h>
#include <rex/memory.h>
#include <rex/stream.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xevent.h>
#include <rex/system/xfile.h>
#include <rex/thread/mutex.h>

#include <rex/cvar.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

// renut-ultimate (2026-11-16, port 143; tw2de_nx's, from nx-mod/rexglue-sdk-nx; off by default).
REXCVAR_DEFINE_BOOL(kernel_scatter_read_offset_zero, false, "Kernel",
                    "tw2de_nx (exact): NtReadFileScatter at byte offset 0 reads from offset 0: only -1 and -2 mean the "
                    "file's own position. false: offset 0 read from wherever the file's position was, as before");

// deadpool-nx (v1.0.1, 25a2e309).
REXCVAR_DEFINE_BOOL(deadpool_xfile_read_position, true, "Kernel",
                    "deadpool-nx: after a read the file's position is the read's offset plus the bytes read, also for "
                    "a read at offset 0. false: a read at offset 0 added to the old position, as before")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace rex::system {

// ---------------------------------------------------------------------------------------------------------------------------------
// fo3 (2026-11-08): the Xbox 360 button glyph textures (textures\\interface\\shared\\button\\general_button_*.ddx) the way the Switch's buttons are
// labelled. The game's input is mapped by position (the bottom button is the Xbox A, which the Switch calls B), so its on-screen A / B and
// X / Y glyphs are swapped here: when the game reads the header of Fallout - Textures.bsa, the (size, offset) of the A and B records (and
// X and Y, and their glow textures) are exchanged, so a request for the A glyph gets the B glyph and the other way round. Nothing on disk
// changes.
namespace {
REXCVAR_DEFINE_BOOL(fo3_button_swap, true, "Input", "fo3: show the Xbox A/B and X/Y button glyphs swapped (the Switch's labels for the same positions)");

struct BsaPatch {
  uint64_t offset;
  uint8_t bytes[8];
};
struct BsaPatches {
  bool ready = false;
  std::vector<BsaPatch> patches;
};
std::mutex g_bsa_mutex;
std::unordered_map<std::string, BsaPatches> g_bsa_patches;

std::string LowerPath(std::string v) {
  for (char& c : v) {
    if (c >= 'A' && c <= 'Z')
      c = char(c - 'A' + 'a');
    if (c == '/')
      c = '\\';
  }
  return v;
}

void BuildBsaPatches(rex::filesystem::File* file, BsaPatches& out) {
  out.ready = true;
  uint8_t h[36];
  size_t n = 0;
  if (XFAILED(file->ReadSync(std::span<uint8_t>(h, sizeof(h)), 0, &n)) || n != sizeof(h) || std::memcmp(h, "BSA\0", 4) != 0) {
    REXSYS_INFO("[fo3] button glyph swap: the archive header could not be read ({} bytes)", n);
    return;
  }
  auto u32 = [&](size_t o) { uint32_t v; std::memcpy(&v, h + o, 4); return v; };
  const uint32_t version = u32(4), folder_off = u32(8), flags = u32(12), fc = u32(16), flc = u32(20), tfn = u32(24), tfln = u32(28);
  if (version != 104 || folder_off != 36 || !(flags & 3) || !fc || !flc || fc > 100000 || flc > 1000000) {
    REXSYS_INFO("[fo3] button glyph swap: unexpected archive header (version {}, flags {:X}, {} folders, {} files)", version, flags, fc, flc);
    return;
  }
  const size_t region = size_t(36) + size_t(fc) * 16 + fc + tfn + size_t(flc) * 16 + tfln;
  std::vector<uint8_t> b(region);
  for (size_t at = 0; at < region;) {  // in pieces: the host file layers may answer a big request short
    const size_t want = std::min<size_t>(region - at, 256 * 1024);
    size_t got = 0;
    if (XFAILED(file->ReadSync(std::span<uint8_t>(b.data() + at, want), at, &got)) || got == 0) {
      REXSYS_INFO("[fo3] button glyph swap: reading the archive's file table failed at {} of {} bytes", at, region);
      return;
    }
    at += got;
  }
  struct Rec { uint64_t at; std::string folder; };
  std::vector<Rec> recs;
  recs.reserve(flc);
  size_t pos = 36 + size_t(fc) * 16;
  std::vector<uint32_t> counts(fc);
  for (uint32_t i = 0; i < fc; ++i)
    std::memcpy(&counts[i], &b[36 + size_t(i) * 16 + 8], 4);
  for (uint32_t i = 0; i < fc; ++i) {
    const uint8_t len = b[pos++];
    std::string name(reinterpret_cast<const char*>(&b[pos]), len ? len - 1 : 0);
    pos += len;
    for (uint32_t k = 0; k < counts[i]; ++k) {
      recs.push_back({uint64_t(pos), name});
      pos += 16;
    }
  }
  if (recs.size() != flc) {
    REXSYS_INFO("[fo3] button glyph swap: the file table has {} records, the header says {}", recs.size(), flc);
    return;
  }
  std::unordered_map<std::string, size_t> index;
  for (size_t k = 0; k < recs.size(); ++k) {
    std::string nm(reinterpret_cast<const char*>(&b[pos]));
    pos += nm.size() + 1;
    index.emplace(LowerPath(recs[k].folder + "\\" + nm), k);
  }
  static const char* const kPairs[][2] = {
      {"textures\\interface\\shared\\button\\general_button_a.ddx", "textures\\interface\\shared\\button\\general_button_b.ddx"},
      {"textures\\interface\\shared\\button\\general_button_x.ddx", "textures\\interface\\shared\\button\\general_button_y.ddx"},
      {"textures\\interface\\shared\\button\\glow_general_button_a.ddx", "textures\\interface\\shared\\button\\glow_general_button_b.ddx"},
      {"textures\\interface\\shared\\button\\glow_general_button_x.ddx", "textures\\interface\\shared\\button\\glow_general_button_y.ddx"},
  };
  uint32_t swapped = 0;
  for (const auto& pr : kPairs) {
    auto a = index.find(pr[0]), c = index.find(pr[1]);
    if (a == index.end() || c == index.end())
      continue;
    const uint64_t oa = recs[a->second].at + 8, oc = recs[c->second].at + 8;  // size, offset
    BsaPatch pa{oa, {}}, pc{oc, {}};
    std::memcpy(pa.bytes, &b[oc], 8);
    std::memcpy(pc.bytes, &b[oa], 8);
    out.patches.push_back(pa);
    out.patches.push_back(pc);
    ++swapped;
  }
  REXSYS_INFO("[fo3] button glyph swap: {} pairs of textures exchanged in the archive's file table", swapped);
}

void ApplyBsaPatches(rex::filesystem::File* file, uint64_t offset, uint8_t* buffer, size_t length) {
  if (!REXCVAR_GET(fo3_button_swap) || !length)
    return;
  const std::string path = LowerPath(file->entry()->path());
  if (path.size() < 20 || path.compare(path.size() - 20, 20, "fallout - textures.bsa") != 0 && path.find("fallout - textures.bsa") == std::string::npos)
    return;
  std::unique_lock<std::mutex> lock(g_bsa_mutex);
  BsaPatches& bp = g_bsa_patches[path];
  if (!bp.ready) {
    REXSYS_INFO("[fo3] button glyph swap: first read of {} (offset {}, {} bytes)", path, offset, length);
    BuildBsaPatches(file, bp);
  }
  for (const BsaPatch& p : bp.patches) {
    const uint64_t lo = std::max<uint64_t>(p.offset, offset), hi = std::min<uint64_t>(p.offset + 8, offset + length);
    for (uint64_t at = lo; at < hi; ++at)
      buffer[at - offset] = p.bytes[at - p.offset];
  }
}
}  // namespace


XFile::XFile(KernelState* kernel_state, rex::filesystem::File* file, bool synchronous)
    : XObject(kernel_state, kObjectType), file_(file), is_synchronous_(synchronous) {
  async_event_ = rex::thread::Event::CreateAutoResetEvent(false);
  assert_not_null(async_event_);
}

XFile::XFile() : XObject(kObjectType) {
  async_event_ = rex::thread::Event::CreateAutoResetEvent(false);
  assert_not_null(async_event_);
}

XFile::~XFile() {
  // TODO(benvanik): signal that the file is closing?
  async_event_->Set();
  file_->Destroy();
}

uint64_t XFile::position() const {
  std::lock_guard<std::mutex> lock(file_lock_);
  return position_;
}

void XFile::set_position(uint64_t value) {
  std::lock_guard<std::mutex> lock(file_lock_);
  position_ = value;
}

X_STATUS XFile::QueryDirectory(X_FILE_DIRECTORY_INFORMATION* out_info, size_t length,
                               const std::string_view file_name, bool restart) {
  std::lock_guard<std::mutex> lock(file_lock_);
  assert_not_null(out_info);

  rex::filesystem::Entry* entry = nullptr;

  if (!file_name.empty()) {
    // Only queries in the current directory are supported for now.
    assert_true(rex::string::utf8_find_any_of(file_name, "\\") == std::string_view::npos);

    find_engine_.SetRule(file_name);

    // Always restart the search?
    find_index_ = 0;
    entry = file_->entry()->IterateChildren(find_engine_, &find_index_);
    if (!entry) {
      return X_STATUS_NO_SUCH_FILE;
    }
  } else {
    if (restart) {
      find_index_ = 0;
    }

    entry = file_->entry()->IterateChildren(find_engine_, &find_index_);
    if (!entry) {
      return X_STATUS_NO_MORE_FILES;
    }
  }

  auto end = reinterpret_cast<uint8_t*>(out_info) + length;
  const auto& entry_name = entry->name();
  if (reinterpret_cast<uint8_t*>(&out_info->file_name[0]) + entry_name.size() > end) {
    assert_always("Buffer overflow?");
    return X_STATUS_NO_SUCH_FILE;
  }

  out_info->next_entry_offset = 0;
  out_info->file_index = static_cast<uint32_t>(find_index_);
  out_info->creation_time = entry->create_timestamp();
  out_info->last_access_time = entry->access_timestamp();
  out_info->last_write_time = entry->write_timestamp();
  out_info->change_time = entry->write_timestamp();
  out_info->end_of_file = entry->size();
  out_info->allocation_size = entry->allocation_size();
  out_info->attributes = entry->attributes();
  out_info->file_name_length = static_cast<uint32_t>(entry_name.size());
  std::memcpy(out_info->file_name, entry_name.data(), entry_name.size());

  return X_STATUS_SUCCESS;
}

X_STATUS XFile::Read(uint32_t buffer_guest_address, uint32_t buffer_length, uint64_t byte_offset,
                     uint32_t* out_bytes_read, uint32_t apc_context, bool notify_completion) {
  std::lock_guard<std::mutex> lock(file_lock_);
  return ReadInternal(buffer_guest_address, buffer_length, byte_offset, out_bytes_read, apc_context,
                      notify_completion);
}

X_STATUS XFile::ReadInternal(uint32_t buffer_guest_address, uint32_t buffer_length,
                             uint64_t byte_offset, uint32_t* out_bytes_read, uint32_t apc_context,
                             bool notify_completion) {
  if (byte_offset == uint64_t(-1)) {
    // Read from current position.
    byte_offset = position_;
  }

  size_t bytes_read = 0;
  X_STATUS result = X_STATUS_SUCCESS;
  // Zero length means success for a valid file object according to Windows
  // tests.
  if (buffer_length) {
    if (UINT32_MAX - buffer_guest_address < buffer_length) {
      result = X_STATUS_ACCESS_VIOLATION;
    } else {
      // Games often read directly to texture/vertex buffer memory - in this
      // case, invalidation notifications must be sent. However, having any
      // memory callbacks in the range will result in STATUS_ACCESS_VIOLATION at
      // least on Windows, without anything being read or any callbacks being
      // triggered. So for physical memory, host protection must be bypassed,
      // and invalidation callbacks must be triggered manually (it's also wrong
      // to trigger invalidation callbacks before reading in this case, because
      // during the read, the guest may still access the data around the buffer
      // that is located in the same host pages as the buffer's start and end,
      // on the GPU - and that must not trigger a race condition).
      uint32_t buffer_guest_high_address = buffer_guest_address + buffer_length - 1;
      rex::memory::BaseHeap* buffer_start_heap = memory()->LookupHeap(buffer_guest_address);
      const rex::memory::BaseHeap* buffer_end_heap =
          memory()->LookupHeap(buffer_guest_high_address);
      if (!buffer_start_heap || !buffer_end_heap ||
          (buffer_start_heap->heap_type() == memory::HeapType::kGuestPhysical) !=
              (buffer_end_heap->heap_type() == memory::HeapType::kGuestPhysical) ||
          (buffer_start_heap->heap_type() == memory::HeapType::kGuestPhysical &&
           buffer_start_heap != buffer_end_heap)) {
        result = X_STATUS_ACCESS_VIOLATION;
      } else {
        rex::memory::PhysicalHeap* buffer_physical_heap =
            buffer_start_heap->heap_type() == memory::HeapType::kGuestPhysical
                ? static_cast<rex::memory::PhysicalHeap*>(buffer_start_heap)
                : nullptr;
        if (buffer_physical_heap && buffer_physical_heap->QueryRangeAccess(
                                        buffer_guest_address, buffer_guest_high_address) !=
                                        memory::PageAccess::kReadWrite) {
          result = X_STATUS_ACCESS_VIOLATION;
        } else {
          result = file_->ReadSync(
              std::span<uint8_t>(
                  buffer_physical_heap
                      ? memory()->TranslatePhysical(
                            buffer_physical_heap->GetPhysicalAddress(buffer_guest_address))
                      : memory()->TranslateVirtual(buffer_guest_address),
                  buffer_length),
              size_t(byte_offset), &bytes_read);
          if (XSUCCEEDED(result)) {
            ApplyBsaPatches(file_, byte_offset, memory()->TranslateVirtual(buffer_guest_address) != nullptr && !buffer_physical_heap
                                                    ? memory()->TranslateVirtual(buffer_guest_address)
                                                    : memory()->TranslatePhysical(buffer_physical_heap->GetPhysicalAddress(buffer_guest_address)),
                            bytes_read);
            // Port 630 (nier-nx, rex/filesystem/read_filter.h): the app's filter sees the bytes read, before the watches.
            if (const auto filter = rex::filesystem::GetReadFilter(); filter && bytes_read && file_->entry()) {
              filter(*file_->entry(), byte_offset,
                     std::span<uint8_t>(buffer_physical_heap
                                            ? memory()->TranslatePhysical(
                                                  buffer_physical_heap->GetPhysicalAddress(buffer_guest_address))
                                            : memory()->TranslateVirtual(buffer_guest_address),
                                        std::min<size_t>(bytes_read, buffer_length)));
            }
            if (buffer_physical_heap) {
              buffer_physical_heap->TriggerCallbacks(
                  rex::thread::global_critical_region::AcquireDirect(), buffer_guest_address,
                  buffer_length, true, true);
            }

            static const bool read_position = REXCVAR_GET(deadpool_xfile_read_position);
            if (read_position) {
              // byte_offset is already the position when the game passed -1 (above).
              position_ = byte_offset + bytes_read;
            } else {
              if (byte_offset) {
                position_ = byte_offset;
              }
              position_ += bytes_read;
            }
          }
        }
      }
    }
  }

  if (out_bytes_read) {
    *out_bytes_read = uint32_t(bytes_read);
  }

  if (notify_completion) {
    XIOCompletion::IONotification notify;
    notify.apc_context = apc_context;
    notify.num_bytes = uint32_t(bytes_read);
    notify.status = result;

    NotifyIOCompletionPorts(notify);

    async_event_->Set();
  }

  return result;
}

X_STATUS XFile::ReadScatter(uint32_t segments_guest_address, uint32_t length, uint64_t byte_offset,
                            uint32_t* out_bytes_read, uint32_t apc_context) {
  std::lock_guard<std::mutex> lock(file_lock_);
  X_STATUS result = X_STATUS_SUCCESS;

  // segments points to an array of buffer pointers of type
  // "FILE_SEGMENT_ELEMENT", but they can just be treated as normal pointers
  rex::be<uint32_t>* segments =
      reinterpret_cast<rex::be<uint32_t>*>(memory()->TranslateVirtual(segments_guest_address));

  // TODO: not sure if this is meant to change depending on buffer address?
  // (only game seen using this always seems to use 4096-byte buffers)
  uint32_t page_size = 4096;

  uint32_t read_total = 0;
  uint32_t read_remain = length;
  while (read_remain) {
    uint32_t read_length = read_remain;
    uint32_t read_buffer = *segments;
    if (read_length > page_size) {
      read_length = page_size;
      segments++;
    }

    uint32_t bytes_read = 0;
    // Port 143 (tw2de_nx, kernel_scatter_read_offset_zero): -1 and -2 mean the file's own position; any other value,
    // 0 included, is an offset. `byte_offset ? ... : -1` read a scatter request at offset 0 from the position.
    static const bool offset_zero = REXCVAR_GET(kernel_scatter_read_offset_zero);
    const bool own_position = byte_offset == uint64_t(-1) || byte_offset == uint64_t(-2);
    result = ReadInternal(
        read_buffer, read_length,
        offset_zero ? (own_position ? byte_offset : byte_offset + read_total)
                    : (byte_offset ? ((byte_offset != -1 && byte_offset != -2) ? byte_offset + read_total
                                                                               : byte_offset)
                                   : -1),
        &bytes_read, apc_context, false);

    if (result != X_STATUS_SUCCESS) {
      break;
    }

    read_total += bytes_read;
    read_remain -= read_length;
  }

  if (out_bytes_read) {
    *out_bytes_read = uint32_t(read_total);
  }

  XIOCompletion::IONotification notify;
  notify.apc_context = apc_context;
  notify.num_bytes = uint32_t(read_total);
  notify.status = result;

  NotifyIOCompletionPorts(notify);

  async_event_->Set();

  return result;
}

X_STATUS XFile::Write(uint32_t buffer_guest_address, uint32_t buffer_length, uint64_t byte_offset,
                      uint32_t* out_bytes_written, uint32_t apc_context) {
  std::lock_guard<std::mutex> lock(file_lock_);
  if (byte_offset == uint64_t(-1)) {
    // Write from current position.
    byte_offset = position_;
  }

  size_t bytes_written = 0;
  X_STATUS result = file_->WriteSync(
      std::span<const uint8_t>(memory()->TranslateVirtual(buffer_guest_address), buffer_length),
      size_t(byte_offset), &bytes_written);
  if (XSUCCEEDED(result)) {
    position_ += bytes_written;
  }

  XIOCompletion::IONotification notify;
  notify.apc_context = apc_context;
  notify.num_bytes = uint32_t(bytes_written);
  notify.status = result;

  NotifyIOCompletionPorts(notify);

  if (out_bytes_written) {
    *out_bytes_written = uint32_t(bytes_written);
  }

  async_event_->Set();
  return result;
}

X_STATUS XFile::SetLength(size_t length) {
  std::lock_guard<std::mutex> lock(file_lock_);
  return file_->SetLength(length);
}

X_STATUS XFile::Rename(const std::filesystem::path& file_path) {
  std::lock_guard<std::mutex> lock(file_lock_);
  return file_->Rename(file_path);
}

void XFile::RegisterIOCompletionPort(uint32_t key, object_ref<XIOCompletion> port) {
  std::lock_guard<std::mutex> lock(completion_port_lock_);

  completion_ports_.push_back({key, port});
}

void XFile::RemoveIOCompletionPort(uint32_t key) {
  std::lock_guard<std::mutex> lock(completion_port_lock_);

  for (auto it = completion_ports_.begin(); it != completion_ports_.end(); it++) {
    if (it->first == key) {
      completion_ports_.erase(it);
      break;
    }
  }
}

bool XFile::Save(stream::ByteStream* stream) {
  REXSYS_DEBUG("XFile {:08X} ({})", handle(), file_->entry()->absolute_path().c_str());

  if (!SaveObject(stream)) {
    return false;
  }

  stream->Write(file_->entry()->absolute_path());
  stream->Write<uint64_t>(position_);
  stream->Write(file_access());
  stream->Write<bool>((file_->entry()->attributes() & rex::filesystem::kFileAttributeDirectory) !=
                      0);
  stream->Write<bool>(is_synchronous_);

  return true;
}

object_ref<XFile> XFile::Restore(KernelState* kernel_state, stream::ByteStream* stream) {
  auto file = new XFile();
  file->kernel_state_ = kernel_state;
  if (!file->RestoreObject(stream)) {
    delete file;
    return nullptr;
  }

  auto abs_path = stream->Read<std::string>();
  uint64_t position = stream->Read<uint64_t>();
  auto access = stream->Read<uint32_t>();
  auto is_directory = stream->Read<bool>();
  auto is_synchronous = stream->Read<bool>();

  REXSYS_DEBUG("XFile {:08X} ({})", file->handle(), abs_path);

  rex::filesystem::File* vfs_file = nullptr;
  rex::filesystem::FileAction action;
  auto res = kernel_state->file_system()->OpenFile(nullptr, abs_path,
                                                   rex::filesystem::FileDisposition::kOpen, access,
                                                   is_directory, false, &vfs_file, &action);
  if (XFAILED(res)) {
    REXSYS_ERROR("Failed to open XFile: error {:08X}", res);
    return object_ref<XFile>(file);
  }

  file->file_ = vfs_file;
  file->position_ = position;
  file->is_synchronous_ = is_synchronous;

  return object_ref<XFile>(file);
}

void XFile::NotifyIOCompletionPorts(XIOCompletion::IONotification& notification) {
  std::lock_guard<std::mutex> lock(completion_port_lock_);

  for (auto port : completion_ports_) {
    notification.key_context = port.first;
    port.second->QueueNotification(notification);
  }
}

}  // namespace rex::system
