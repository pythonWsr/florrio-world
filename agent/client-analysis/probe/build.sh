#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
command -v em++ >/dev/null || { echo 'Activate emsdk first' >&2; exit 1; }
mkdir -p build/web build/node
em++ --version > build/compiler.txt
args=(-std=c++17 -O1 -ffp-contract=off -fno-fast-math -sASSERTIONS=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sINITIAL_MEMORY=268435456 -sALLOW_MEMORY_GROWTH=0 -sEXIT_RUNTIME=0)
em++ wheel.cpp "${args[@]}" --no-entry -sENVIRONMENT=node -o build/node/wheel.mjs
em++ wheel.cpp "${args[@]}" -DDEMO_WEB -sENVIRONMENT=web -o build/web/wheel.mjs
cp demo.html build/web/index.html
for target in web node; do
    test -s "build/$target/wheel.wasm"
    node --check "build/$target/wheel.mjs"
done
