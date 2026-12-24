#!/bin/sh
# Compile le moteur en WebAssembly (nécessite clang + wasm-ld). Résultat : editor/ps.wasm
set -e
cd "$(dirname "$0")/../runtime"
clang --target=wasm32 -O3 -DPS_RESET_NAME='"R"' -ffreestanding -nostdlib -nostdlibinc -fno-builtin-memset -fno-builtin-memcpy \
  -std=gnu11 -Wall -Iinclude -Iplatform/web/inc \
  src/render.c src/gfx_soft.c src/scene_load.c src/audio.c src/game.c src/app.c src/game_load.c platform/web/web_main.c \
  -Wl,--no-entry -Wl,-z,stack-size=262144 -Wl,--initial-memory=67108864 -Wl,--strip-all \
  -o ../editor/ps.wasm
ls -l ../editor/ps.wasm
