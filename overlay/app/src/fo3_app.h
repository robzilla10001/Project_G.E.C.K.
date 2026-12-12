// fo3 - Fallout 3 (title 425307D5, TU3) recompiled with ReXGlue. The app: paths, DLC, and reNut's Direct3D-level renderer
// (plume: Vulkan on the PC, deko3d on the Switch) instead of the SDK's emulated Xenos GPU.

#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <functional>
#include <memory>
#include <optional>

#include <rex/cvar.h>
#include "banjo_pgo.h"
#include <rex/filesystem.h>
#include <rex/rex_app.h>
#include <rex/ui/window.h>

#include "dlc_install.h"
#include "profiler/profiler.h"
#include "renut_engine/gpu/banjo_renut_select.h"
#include "renut_engine/gpu/overlay/app_integration.h"

// banjo_gpu_boost (src/cpu/banjo_enhancements.cpp, from sa2-nx; docs_src/renut-nx/enhancements-reference.md "Clocks"): in handheld mode ask Horizon's
// performance manager (apm) for the official 0x92220008 profile, GPU 460.8 MHz with the memory clock unchanged (the console runs 307.2 MHz
// without it). Not an overclock: the same API commercial games use; the SDK (src/ui/switch_apm.cpp) checks the real clocks for 1.5 s and reverts
// if the memory clock moved; docked it requests nothing. Banjo's app calls it once before setup (renut_app.h); Fallout 3 never did.
REXCVAR_DECLARE(bool, banjo_gpu_boost);
#if defined(__SWITCH__)
extern "C" void RexSwitchApmRequestGpuMhz(int mhz);  // sdk/src/ui/switch_apm.cpp (Switch builds only)
extern "C" void RexSwitchApmApply(void);
#endif

static inline std::string g_xexp_note;  // logged once logging is up (OnPostInitLogging)

class Fo3App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Fo3App>(new Fo3App(ctx, "fo3", PPCImageConfig));
  }

  // No SDK graphics system and no GPU plugin: the renderer is the app's (detached mode).
  void OnPreSetup(rex::RuntimeConfig& config) override {
#if defined(__SWITCH__)
    if (REXCVAR_GET(banjo_gpu_boost)) {
      RexSwitchApmRequestGpuMhz(460);
      RexSwitchApmApply();
    }
#endif
    if (banjo::renut_gpu::Active()) renut::gpu::ConfigureRuntime(config);
  }

  // reNut's renderer draws the SDK's ImGui through its own plume drawer and resizes its swapchain itself.
  std::unique_ptr<rex::ui::ImmediateDrawer> OnCreateImmediateDrawer() override {
    if (banjo::renut_gpu::Active()) return renut::gpu::CreateOverlayDrawer();
    return rex::ReXApp::OnCreateImmediateDrawer();
  }
  void OnWindowPixelSizeChanged(uint32_t pixel_width, uint32_t pixel_height) override {
    rex::ReXApp::OnWindowPixelSizeChanged(pixel_width, pixel_height);
    if (banjo::renut_gpu::Active()) renut::gpu::OnWindowResized();
  }

  // The window exists here: the renderer comes up first.
  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
    if (banjo::renut_gpu::Active()) renut::gpu::StartRenderer(app_context(), [this] { return imgui_drawer(); });
    return rex::ReXApp::OnFinalizePaths(defaults, std::move(resume));
  }

  // DLC packages in the "dlc" folder next to the executable are installed before the game starts.
  void OnPostInitLogging() override {
#ifdef FO3_FLAVOR
    REXLOG_INFO("[fo3] build stamp {} {} (BUILD 59: diet + 592 copies + thumbnail recency + occlusion-query answers + depth bias + spin diagnostics (lock owner) + optional Sleep(0) back-off; FLAVOR {})", __DATE__, __TIME__, FO3_FLAVOR);
#else
    REXLOG_INFO("[fo3] build stamp {} {} (BUILD 59: diet + 592 copies + thumbnail recency + occlusion-query answers + depth bias + spin diagnostics (lock owner) + optional Sleep(0) back-off)", __DATE__, __TIME__);
#endif
    if (!g_xexp_note.empty()) REXLOG_INFO("TU3: {}", g_xexp_note);
  }

  void OnPostSetup() override {
    fo3::dlc::InstallPackages(runtime());
    banjo::pgo::Start();  // use6: unconditional (stub unless BANJO_PGO_GENERATE): the old guard FO3_PGO_BUILD is not defined by the base's CMake (gen6b wrote no profile)
    banjo::profiler::Start();  // Switch: the stall watchdog (thread dumps when the game loop stops) and the CPU profiler
  }

  void OnShutdown() override {
    banjo::pgo::Stop();
    if (banjo::renut_gpu::Active()) renut::gpu::ShutdownRenderer();
  }

  // Paths when none were given (the Switch has no command line): "assets" (the extracted disc) and "update" (TU3's
  // default.xexp + Update.esp, unpacked) next to the executable.
  void OnConfigurePaths(rex::PathConfig& paths) override {
    const auto folder = rex::filesystem::GetExecutableFolder();
    std::error_code ec;
    if (paths.game_data_root.empty() && !folder.empty() && std::filesystem::is_directory(folder / "assets", ec))
      paths.game_data_root = folder / "assets";
    if (paths.update_data_root.empty() && !folder.empty() && std::filesystem::is_directory(folder / "update", ec))
      paths.update_data_root = folder / "update";
    // The title update's code patch is applied from a default.xexp next to default.xex: take it from the update folder when it is not
    // there (or is not the same size). Copied with plain reads and writes and verified.
    if (!paths.game_data_root.empty() && !paths.update_data_root.empty()) {
      const auto have = paths.game_data_root / "default.xexp";
      const auto from = paths.update_data_root / "default.xexp";
      const auto from_size = std::filesystem::exists(from, ec) ? std::filesystem::file_size(from, ec) : uintmax_t(0);
      const auto have_size = std::filesystem::exists(have, ec) ? std::filesystem::file_size(have, ec) : uintmax_t(0);
      if (from_size && have_size != from_size) {
        std::ifstream in(from, std::ios::binary);
        std::ofstream out(have, std::ios::binary | std::ios::trunc);
        out << in.rdbuf();
        out.close();
        const auto now = std::filesystem::exists(have, ec) ? std::filesystem::file_size(have, ec) : uintmax_t(0);
        g_xexp_note = "default.xexp: update " + std::to_string(from_size) + " bytes, game folder had " + std::to_string(have_size) +
                      ", copied -> " + std::to_string(now) + " bytes";
      } else {
        g_xexp_note = "default.xexp: update " + std::to_string(from_size) + " bytes, game folder " + std::to_string(have_size) + " bytes";
      }
    }
  }
};
