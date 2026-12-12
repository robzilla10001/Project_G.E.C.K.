#!/usr/bin/env bash
# Make the Switch's shader package from the shaders the PC build has captured (Xenos microcode -> SPIR-V -> GLSL -> deko3d's uam).
#   scripts/build_switch_shaders.sh
# Needs: a finished PC build whose shader_capture folder has been filled by playing (README, "Shader capture"),
#        spirv-cross on PATH, a C++ compiler for the host tool uam (built here from the base's thirdparty copy).
source "$(dirname "$0")/common.sh"
require_tree; need cmake build; need ninja build; need spirv-cross "package spirv-cross"; need python3 build
A="$GECK_TREE/app"; BLD="$A/out/build/pc"
EXE="$BLD/xenos_recomp/build/XenosRecomp/XenosRecomp"
[ -x "$EXE" ] || { echo "error: $EXE missing: build the PC version first (scripts/build_pc.sh)" >&2; exit 1; }
COMMON="$A/thirdparty/reblue-XenosRecomp/XenosRecomp/shader_common.h"
DUMP="$A/out/renut_shader_dump"
T="$GECK_TREE/out/deko3d_tools"; mkdir -p "$T/spirv-cross-build" "$T/uam-build"
ln -sf "$(command -v spirv-cross)" "$T/spirv-cross-build/spirv-cross"; ln -sf "$(command -v spirv-cross)" "$T/spirv-cross-build/spirv-cross.exe"
echo "== host tool uam (deko3d's shader compiler)"
CCOMP="$(command -v clang || command -v cc)"; CXXCOMP="$(command -v clang++ || command -v c++)"
cmake -S "$A/thirdparty/uam" -B "$T/uam-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$CCOMP" -DCMAKE_CXX_COMPILER="$CXXCOMP" >/dev/null
ninja -C "$T/uam-build" uam_tool >/dev/null   # produces the executable "uam"
[ -x "$T/uam-build/uam" ] || { echo "error: uam was not built" >&2; exit 1; }
ln -sf "$T/uam-build/uam" "$T/uam-build/uam.exe"

cp -n "$BLD"/shader_capture/*.bin "$DUMP"/ 2>/dev/null || true
N=$(ls "$DUMP"/*.bin 2>/dev/null | wc -l); [ "$N" -gt 0 ] || { echo "error: no shader containers in $DUMP or $BLD/shader_capture: play the PC build first" >&2; exit 1; }
echo "shader containers: $N"
W="$GECK_TREE/out/deko3d_shaders"; rm -rf "$W"; mkdir -p "$W/spirv"
cd "$GECK_TREE"
echo "== 1. XenosRecomp with SPIR-V output"
BANJO_DEKO3D_SPIRV_DIR="$W/spirv" "$EXE" "$DUMP" "$W/shader_cache_deko3d.cpp" "$COMMON" 2>&1 | tail -3
echo "== 2. SPIRV-Cross -> GLSL -> uam"
python3 -I tools/deko3d_shaders.py --spirv "$W/spirv" --out "$W" 2>&1 | tail -8
echo "== 3. GLSL passes"
python3 -I tools/deko3d_glsl_opt.py --in "$W/glsl" --out "$W/glsl_opt" --passes scalecodes,scale1,fragscale,alpha,tess,bonerow,vszero,vsout,pszero,pred,predmul,sext,bool01,sel,alphamask,earlyhoist,ifmerge,dowhile,selsame,deadcomp,guardsel,lightbranch,nullps,txq,earlyz,gpr32,bonesel,aw4,skinonce 2>&1 | tail -3
echo "== 4. package"
mkdir -p "$A/out/renut_switch"
python3 -I tools/deko3d_shader_package.py --glsl "$W/glsl_opt" --out "$A/out/renut_switch" 2>&1 | tail -4
echo "== 5. Switch copy of the PC shader cache"
python3 -I tools/renut_switch_shader_cache.py --pc "$BLD" 2>&1 | tail -4
ls -la "$A/out/renut_switch"
echo "shader package ready"
