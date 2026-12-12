#!/usr/bin/env bash
# Build the Nintendo Switch NRO with devkitA64.     scripts/build_switch.sh [plain|generate|use]
#   plain     no profile, no LTO (fastest build; for trying things)
#   generate  instrumented build that records a profile on the console (PGO step 1; also LTO)
#   use       the speed build: profile-guided (profile in $GECK_TREE/pgo-inplace) + LTO       <- what the release NRO is
# Result: $GECK_TREE/app/out/build/switch-<mode>/renut.nro   (rename it fo3.nro on the SD card)
# Needs: devkitPro with devkitA64 + libnx + deko3d (DEVKITPRO, default /opt/devkitpro), cmake, ninja, python3, glslang-tools, spirv-cross.
# Run scripts/codegen.sh and scripts/build_switch_shaders.sh first. Never run two Switch builds at once.
source "$(dirname "$0")/common.sh"
MODE="${1:-use}"; case "$MODE" in plain|generate|use) ;; *) echo "usage: $0 [plain|generate|use]" >&2; exit 1;; esac
require_tree; need cmake build; need ninja build; need glslangValidator "package glslang-tools"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"; export DEVKITA64="${DEVKITA64:-$DEVKITPRO/devkitA64}"
export PATH="$DEVKITA64/bin:$DEVKITPRO/tools/bin:$PATH"
need aarch64-none-elf-gcc "install devkitA64 (devkitPro)"
A="$GECK_TREE/app"; G="$A/generated"
[ -f "$A/out/renut_switch/shader_cache_switch.cpp" ] || { echo "error: no Switch shader package: run scripts/build_switch_shaders.sh first" >&2; exit 1; }
# guards: the generated tree must be the post-codegen ("diet") form and newer than its config
for c in "$A"/config/fo3_*.toml; do [ "$c" -nt "$G/codegen.stamp" ] && { echo "error: $c is newer than the generated code: run scripts/codegen.sh again" >&2; exit 1; }; done
F=$(grep -l "DEFINE_REX_FUNC(sub_822A6578)" "$G"/renut_recomp.*.cpp | head -1)
grep -A12 "DEFINE_REX_FUNC(sub_822A6578)" "$F" | grep -q "PPCRegister r12{};" || { echo "error: generated code is not in the post-codegen form: run scripts/codegen.sh" >&2; exit 1; }
# the build checks that the host shader tools exist: point the spirv-cross link at this machine's copy (the shader package
# step may have run elsewhere, e.g. in another container)
T="$GECK_TREE/out/deko3d_tools"
if command -v spirv-cross >/dev/null; then mkdir -p "$T/spirv-cross-build"; ln -sf "$(command -v spirv-cross)" "$T/spirv-cross-build/spirv-cross.exe"; fi
# the Switch build links a Vulkan archive it never uses: an empty one satisfies it
STUB="${GECK_NVK_STUB:-$GECK_TREE/out/nvk-stub}"; mkdir -p "$STUB/lib" "$STUB/include"
[ -f "$STUB/lib/libvulkan.a" ] || aarch64-none-elf-ar rc "$STUB/lib/libvulkan.a"
EXTRA=""
case "$MODE" in
  generate) EXTRA="-DBANJO_PGO=generate -DBANJO_SWITCH_LTO=ON";;
  use)      [ -d "$GECK_TREE/pgo-inplace" ] || { echo "error: no profile in $GECK_TREE/pgo-inplace (the switch branch ships ours)" >&2; exit 1; }
            EXTRA="-DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON";;
esac
B="out/build/switch-$MODE"; cd "$A"
cmake -S . -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$GECK_TREE/tools/switch/cmake/switch-devkitA64.cmake" \
  -DREXSDK_DIR="$GECK_TREE/sdk" -DREXGLUE_SWITCH_NVK_SDK="$STUB" -DPython3_EXECUTABLE="$(command -v python3)" -DPYTHON_EXECUTABLE="$(command -v python3)" \
  -DBLUR_FPCR_ONE_MODE=OFF -DSASRT_VMX_FAST_ESTIMATES=OFF -DSASRT_VMX_FUSED_MADD=OFF -DBLUR_FMADDS_SINGLE=OFF \
  -DBANJO_GLSLANG_VALIDATOR="$(command -v glslangValidator)" -DBANJO_PGO_DIR_IN_PLACE="$GECK_TREE/pgo-inplace" -DBANJO_PGO_DIR="$GECK_TREE/pgo" $EXTRA
cmake --build "$B" -j"$GECK_JOBS" -- -k 0
ls -la "$A/$B/renut.nro"
echo "Switch $MODE build done"
