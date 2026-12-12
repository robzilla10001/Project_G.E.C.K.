#!/usr/bin/env bash
# Assemble the build tree: the public base (ChanseyIsTheBest/renut_nx_ultimate_base, pinned commit) + this repository's overlay.
#   scripts/setup_tree.sh          (GECK_TREE=<dir> to choose where; default <repo>/build-tree)
# Safe to re-run: the overlay is copied again; an existing tree from another commit is refused.
source "$(dirname "$0")/common.sh"
need git "needed to fetch the base"
if [ -d "$GECK_TREE" ] && [ -n "$(ls -A "$GECK_TREE" 2>/dev/null)" ]; then
  [ "$(git -C "$GECK_TREE" rev-parse HEAD 2>/dev/null || true)" = "$GECK_BASE_COMMIT" ] || { echo "error: $GECK_TREE exists and is not the pinned base commit; choose another GECK_TREE or remove it" >&2; exit 1; }
  echo "== base already present in $GECK_TREE"
else
  echo "== fetching the base ($GECK_BASE_COMMIT) into $GECK_TREE"
  mkdir -p "$GECK_TREE"
  git -C "$GECK_TREE" init -q
  git -C "$GECK_TREE" remote add origin "$GECK_BASE_URL"
  git -C "$GECK_TREE" fetch -q --depth 1 origin "$GECK_BASE_COMMIT"
  git -C "$GECK_TREE" checkout -q FETCH_HEAD
fi

echo "== applying the overlay"
# the base ships profiles for its own games; ours (switch branch) replaces them
rm -rf "$GECK_TREE/pgo" "$GECK_TREE/pgo-inplace"
(cd "$GECK_ROOT/overlay" && tar cf - --exclude=DELETED_FROM_BASE.txt .) | (cd "$GECK_TREE" && tar xf -)
while IFS= read -r f; do [ -n "$f" ] && rm -f "$GECK_TREE/$f"; done < "$GECK_ROOT/overlay/DELETED_FROM_BASE.txt"
mkdir -p "$GECK_TREE/app/out/renut_shader_dump"

if [ -d "$GECK_GAME/assets" ]; then
  echo "== linking the game files from $GECK_GAME"
  for d in assets update dlc; do [ -d "$GECK_GAME/$d" ] && ln -sfn "$GECK_GAME/$d" "$GECK_TREE/app/$d"; done
else
  echo "note: no game files at $GECK_GAME yet (run scripts/extract_game_data.sh, then this script again)"
fi
echo "build tree ready: $GECK_TREE"
