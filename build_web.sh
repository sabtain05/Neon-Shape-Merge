#!/usr/bin/env bash
# Builds the WebAssembly bundle into public/ (index.html + index.js + index.wasm).
# The public/ folder is exactly what gets uploaded to CrazyGames (drag & drop the folder, not a zip).
# Usage: RAYLIB_SRC=/path/to/raylib/src ./build_web.sh   (requires an activated emsdk)
set -euo pipefail
RAYLIB_SRC="${RAYLIB_SRC:-raylib/src}"
mkdir -p public
em++ -o public/index.html main.cpp -Os -Wall -std=c++17 \
  "$RAYLIB_SRC/libraylib.a" -I"$RAYLIB_SRC" -L"$RAYLIB_SRC" \
  -s USE_GLFW=3 -s FULL_ES2=1 -s ALLOW_MEMORY_GROWTH=1 \
  --shell-file shell.html -DPLATFORM_WEB
du -ch public/* | tail -n 1
