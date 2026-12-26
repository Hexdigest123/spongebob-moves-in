#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
prefix=$(realpath -e "$1")
out=$(realpath -m "$2")
export PKG_CONFIG_LIBDIR=$prefix/lib/pkgconfig PKG_CONFIG_PATH=
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-4}
for video in ON OFF; do
    build=$out/debug-$video
    cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Debug -DTOWN_SANITIZERS=ON -DTOWN_VIDEO=$video
    cmake --build "$build"
    TOWN_SAVE_PATH="$build/layout.v1" UBSAN_OPTIONS=halt_on_error=1 \
        ctest --test-dir "$build" --output-on-failure --no-tests=error -j 4
    TOWN_SAVE_PATH="$build/smoke.v1" UBSAN_OPTIONS=halt_on_error=1 \
        "$build/bikini-bottom" --smoke-test
done
