// Project G.E.C.K.: installs Xbox 360 DLC packages (LIVE / PIRS / CON, content type 2, this title) from a "dlc" folder
// next to the executable (sdmc:/switch/fo3/dlc on the Switch) when the game starts. Modelled on reNut upstream's installer
// (katamari-nx app/src/renut_engine/dlc_install.cpp, GPL-3.0, credit reNut); trimmed to what Fallout 3 needs.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xam/content_manager.h>

namespace fo3::dlc {

namespace detail {
namespace fs = std::filesystem;

// An Xbox 360 package header (big-endian): magic, content type at 0x344, title id at 0x360, display name (UTF-16) at 0x411.
constexpr size_t kHeaderBytes = 0x500;
inline uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }

struct Package {
  uint32_t content_type = 0, title_id = 0;
  std::string name;
};

inline bool ReadPackage(const fs::path& path, Package& out) {
  std::ifstream f(path, std::ios::binary);
  std::array<uint8_t, kHeaderBytes> h{};
  if (!f.read(reinterpret_cast<char*>(h.data()), h.size())) return false;
  const std::string magic(reinterpret_cast<const char*>(h.data()), 4);
  if (magic != "LIVE" && magic != "PIRS" && magic != "CON ") return false;
  out.content_type = Be32(h.data() + 0x344);
  out.title_id = Be32(h.data() + 0x360);
  for (size_t i = 0; i < 64; ++i) {
    const uint8_t* c = h.data() + 0x411 + 2 * i;
    const uint16_t ch = uint16_t(c[0] << 8 | c[1]);
    if (!ch) break;
    out.name.push_back(ch < 0x80 ? char(ch) : '?');
  }
  return true;
}
}  // namespace detail

// Install every package of this title (content type 2) in <exe folder>/dlc that was not installed before.
inline void InstallPackages(rex::Runtime* runtime) {
  namespace fs = std::filesystem;
  if (!runtime || !runtime->kernel_state()) return;
  const fs::path folder = rex::filesystem::GetExecutableFolder() / "dlc";
  std::error_code ec;
  if (!fs::is_directory(folder, ec)) return;

  std::vector<fs::path> files;
  for (const auto& e : fs::directory_iterator(folder, ec))
    if (e.is_regular_file(ec) && e.path().filename() != "installed.txt") files.push_back(e.path());
  std::sort(files.begin(), files.end());
  if (files.empty()) return;

  const uint32_t title_id = runtime->kernel_state()->title_id();
  const fs::path list_path = folder / "installed.txt";
  std::vector<std::string> installed;
  {
    std::ifstream f(list_path);
    for (std::string line; std::getline(f, line);)
      if (!line.empty()) installed.push_back(line);
  }
  int newly = 0, present = 0;
  for (const fs::path& path : files) {
    const std::string file_name = path.filename().string();
    detail::Package p;
    if (!detail::ReadPackage(path, p)) {
      REXLOG_WARN("DLC: {} is not an Xbox 360 package; left alone", file_name);
      continue;
    }
    if (p.title_id != title_id || p.content_type != 2) {
      REXLOG_WARN("DLC: {} ({}) is not DLC for this title (title {:08X}, type {:X}); left alone", file_name, p.name,
                  p.title_id, p.content_type);
      continue;
    }
    const std::string entry = file_name + " " + std::to_string(fs::file_size(path, ec));
    if (std::find(installed.begin(), installed.end(), entry) != installed.end()) {
      ++present;
      continue;
    }
    REXLOG_INFO("DLC: installing {} ({})...", p.name, file_name);
    const auto result = runtime->kernel_state()->content_manager()->InstallContent(path);
    if (result != 0) {
      REXLOG_ERROR("DLC: {} did not install (error {:08X})", p.name, unsigned(result));
      continue;
    }
    REXLOG_INFO("DLC: {} installed", p.name);
    installed.push_back(entry);
    ++newly;
  }
  if (newly) {
    std::ofstream f(list_path, std::ios::trunc);
    for (const auto& l : installed) f << l << "\n";
  }
  REXLOG_INFO("DLC: {} package(s) installed now, {} already installed", newly, present);
}

}  // namespace fo3::dlc
