#!/usr/bin/env bash
# Run inside an extracted source release or a hydrated checkout on Linux x86_64.
set -euo pipefail
if [[ $# != 4 || ($1 != windows && $1 != linux) ]]; then
    echo "Usage: bash $0 linux|windows DEPENDENCY_PREFIX OUTPUT_ROOT COMMIT" >&2
    exit 2
fi
cd "$(dirname "$0")/.."
platform=$1
prefix=$(realpath -e "$2")
out=$(realpath -m "$3")
commit=$4
export PKG_CONFIG_LIBDIR=$prefix/lib/pkgconfig PKG_CONFIG_PATH=
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-4}
export TOWN_SAVE_PATH=$out/layout.v1
build=$out/build
flags=()
if [[ $platform == windows ]]; then
    flags+=("-DCMAKE_TOOLCHAIN_FILE=$PWD/packaging/mingw.cmake")
fi
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DTOWN_VIDEO=ON "${flags[@]}"
cmake --build "$build"
if [[ $platform == linux ]]; then
    ctest --test-dir "$build" --output-on-failure --no-tests=error -j 4
fi
python3 packaging/package.py "$platform" --build "$build" --prefix "$prefix" \
    --commit "$commit" --dist "$out/dist"
if [[ $platform == linux ]]; then
    bash packaging/linux/verify.sh "$out/dist/BikiniBottom-linux-x86_64.AppImage"
fi
