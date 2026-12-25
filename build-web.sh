#!/usr/bin/env bash
set -euo pipefail
emcmake cmake -B build-web -S . ${HOVERRACE_CMAKE_CACHE:+-C "$HOVERRACE_CMAKE_CACHE"}
cmake --build build-web
