#!/usr/bin/env bash
# Run the PC build.        scripts/run_pc.sh [extra game arguments]
# The game files come from GECK_GAME (see extract_game_data.sh). Saves and settings go to GECK_TREE/userdata (build-tree/userdata) by default; GECK_USERDATA overrides.
# Run from the build folder on purpose: the game writes shaders it has not seen before to ./shader_capture there,
# and the next scripts/build_pc.sh run compiles them into the shader cache (see the README, "Shader capture").
source "$(dirname "$0")/common.sh"
require_tree; require_game
B="$GECK_TREE/app/out/build/pc"; [ -x "$B/renut" ] || { echo "error: $B/renut missing: run scripts/build_pc.sh first" >&2; exit 1; }
USERDATA="${GECK_USERDATA:-$GECK_TREE/userdata}"; mkdir -p "$USERDATA"
[ -e "$B/dlc" ] || ln -sfn "$GECK_GAME/dlc" "$B/dlc"
cd "$B"
exec env LD_LIBRARY_PATH="$GECK_TREE/sdk/out/linux-amd64${GECK_LD_LIBRARY_PATH:+:$GECK_LD_LIBRARY_PATH}" ./renut --game_data_root "$GECK_GAME/assets" --update_data_root "$GECK_GAME/update" --user_data_root "$USERDATA" "$@"
