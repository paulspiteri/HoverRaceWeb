#!/usr/bin/env bash
set -euo pipefail
cmake -B build -S . ${HOVERRACE_CMAKE_CACHE:+-C "$HOVERRACE_CMAKE_CACHE"}
cmake --build build

if [[ ${1:-} == --run ]]; then
    cd build/out
    exec ./GameSDL
fi
