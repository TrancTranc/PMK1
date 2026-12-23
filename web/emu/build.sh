#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The firmware in the browser: web/emu/sloop_web.c compiled to WebAssembly with Emscripten, plus the page
# (after Felucca's web/emu/build.sh, hugelton/Felucca, GPL-3.0).
#   sh web/emu/build.sh   ->  build/emu/{index.html, worklet.js, sloop.wasm, fonts/}
# Run after one ./build.sh or tools/build.py generate() (build/gen: the tables, the fonts, the samples).
# -ffp-contract=off: no fused multiply-adds, as the host build.
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/felucca_tables.h ] || { echo "emu: run ./build.sh once first (build/gen)"; exit 1; }
command -v emcc >/dev/null 2>&1 || { echo "emu: no emcc (Emscripten)"; exit 1; }
KID="${KARMA_KID:-1}"                                # 1: My First Groovebox (firmware/src/kid.c), 0: KARMA itself
mkdir -p build/emu/fonts
KARMA_KID="$KID" python3 tools/gen_samples.py build/gen/felucca_samples.h      # (the kid build has the sampled piano)
sh tools/plx_host.sh em++ >/dev/null                 # Plaits' models (firmware/mi, C++) -> build/emu/libplx.a
emcc -O2 -DKARMA_KID="$KID" -ffp-contract=off -std=gnu99 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests \
    --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sFILESYSTEM=0 \
    -o build/emu/sloop.wasm web/emu/sloop_web.c build/emu/libplx.a -sDEFAULT_TO_CXX
cp web/emu/index.html web/emu/worklet.js web/emu/cheatsheet.html build/emu/
cp web/emu/fonts/* build/emu/fonts/
if [ "$KID" = 1 ]; then                              # the page's own hints for it
    sed -e 's/^<html lang="en">/<html lang="en" data-kid>/' -e 's|<title>KARMA simulator</title>|<title>My First Groovebox simulator</title>|' \
        web/emu/index.html > build/emu/index.html
fi
echo "emu: build/emu ($(wc -c < build/emu/sloop.wasm | tr -d ' ') B wasm)"
