// fo3 (2026-11-21): differential trace of guest function entries (PC test builds only: fo3-ref and fo3-diet), compact form.
// REX_FUNC_PROLOGUE (generated pch, patched by work/fo3_trace_apply.sh) calls fo3_trace_enter(__func__). The first 4 threads that run guest code
// are recorded: thread 0 (the guest main thread) up to FO3_TRACE_N entries (default 2,000,000), the others up to 300,000. After FO3_TRACE_SECS
// seconds (default 150), or when one reaches its limit, FO3_TRACE_OUT.t<k> gets: a line "<unique names>", the names one a line, then the
// sequence as little-endian uint32 ids; then the process exits.
#if !defined(__SWITCH__)  // PC differential-trace helper only (uses POSIX signals the Switch toolchain lacks)
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <csignal>
#include <cstring>

namespace {
constexpr int kThreads = 4;
std::atomic<int> g_next{0};
thread_local int t_id = -1;
std::vector<const char*> g_names[kThreads];
std::vector<uint32_t> g_args[kThreads];
size_t g_limit[kThreads] = {2000000, 300000, 300000, 300000};
const char* g_out = nullptr;
std::atomic<bool> g_dumped{false};
size_t g_calls0 = 0; size_t g_pos0 = 0; bool g_wrapped0 = false;   // main thread = ring buffer of g_limit[0] entries

void Dump() {
  if (g_dumped.exchange(true)) return;
  for (int k = 0; k < kThreads; ++k) {
    std::string path = std::string(g_out) + ".t" + std::to_string(k);
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) continue;
    if (k == 0 && g_wrapped0) { std::rotate(g_names[0].begin(), g_names[0].begin() + g_pos0, g_names[0].end()); std::rotate(g_args[0].begin(), g_args[0].begin() + g_pos0, g_args[0].end()); }
    const size_t n = g_names[k].size();
    std::unordered_map<const char*, uint32_t> ids;
    std::vector<const char*> table;
    std::vector<uint32_t> seq(n);
    for (size_t i = 0; i < n; ++i) {
      auto it = ids.find(g_names[k][i]);
      if (it == ids.end()) { it = ids.emplace(g_names[k][i], uint32_t(table.size())).first; table.push_back(g_names[k][i]); }
      seq[i] = it->second;
    }
    std::fprintf(f, "%zu\n", table.size());
    for (const char* s : table) std::fprintf(f, "%s\n", s);
    std::fwrite(seq.data(), sizeof(uint32_t), n, f);
    std::fwrite(g_args[k].data(), sizeof(uint32_t), n, f);
    std::fclose(f);
  }
  _exit(0);
}
}  // namespace

static void OnCrash(int) { Dump(); }
static void Arm() {
  struct sigaction sa; std::memset(&sa, 0, sizeof sa); sa.sa_handler = OnCrash; sigemptyset(&sa.sa_mask); sa.sa_flags = SA_NODEFER;
  sigaction(SIGTRAP, &sa, nullptr); sigaction(SIGSEGV, &sa, nullptr); sigaction(SIGABRT, &sa, nullptr); sigaction(SIGILL, &sa, nullptr); sigaction(SIGBUS, &sa, nullptr);
}
extern "C" void fo3_trace_enter(const char* name, uint32_t r3) {
  if (t_id == -1) {
    const int k = g_next.fetch_add(1);
    if (k == 0) {
      if (const char* n = std::getenv("FO3_TRACE_N")) g_limit[0] = size_t(std::atoll(n));
      g_out = std::getenv("FO3_TRACE_OUT");
      Arm();
      for (int i = 0; i < kThreads; ++i) { g_names[i].reserve(g_limit[i] + 16); g_args[i].reserve(g_limit[i] + 16); }
      const char* s = std::getenv("FO3_TRACE_SECS");
      const int secs = s ? std::atoi(s) : 150;
      if (g_out) std::thread([secs] { std::this_thread::sleep_for(std::chrono::seconds(secs)); Dump(); }).detach();
    }
    t_id = k < kThreads ? k : 99;
    if (k != 0 && !g_out) { static const char* o = std::getenv("FO3_TRACE_OUT"); g_out = o; }
  }
  if (t_id >= kThreads || !g_out) return;
  if (t_id == 0 && (++g_calls0 & 0xFFFFF) == 0) Arm();
  auto& v = g_names[t_id];
  if (v.size() < g_limit[t_id]) { v.push_back(name); g_args[t_id].push_back(r3); }
  else if (t_id == 0) { v[g_pos0] = name; g_args[0][g_pos0] = r3; if (++g_pos0 == g_limit[0]) g_pos0 = 0; g_wrapped0 = true; }
}

#endif  // !__SWITCH__
