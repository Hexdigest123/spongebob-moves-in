#!/usr/bin/env bash
# Build in a private directory and install into a dedicated prefix per target.
set -euo pipefail
export LC_ALL=C
jobs=${3-$(nproc)}
if [[ $# -lt 2 || $# -gt 3 || ! $1 =~ ^(linux|windows)$ || $2 != /* || ! $jobs =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: bash $0 linux|windows ABS_PREFIX [jobs]" >&2
    exit 2
fi
mkdir -p "$2"
prefix=$(realpath "$2")
work=$(mktemp -d "$prefix/.build.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
export TMPDIR="$work"
cd "$work"

ray_url=https://codeload.github.com/raysan5/raylib/tar.gz/02566453880e06bec97f5b8160fa6fe1e98397ca
ray_sha=46d2b8ab1960480d197d84e6d01620c1d920603c2970169c8964d5e6f7a1085a
ff_url=https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz
ff_sha=8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac
download() {
    curl --proto '=https' -fsSL --retry 3 "$1" -o "$3"
    echo "$2  $3" | sha256sum -c -
}
fetch() {
    download "$1" "$2" "$3.tar"
    mkdir "$3"
    tar -xf "$3.tar" -C "$3" --strip-components=1
}
fetch "$ray_url" "$ray_sha" ray
fetch "$ff_url" "$ff_sha" ff

cross=
backend=-D_GLFW_X11
libs="-lm -lpthread -ldl -lX11"
flags=(
    --prefix=/ --disable-static --enable-shared --disable-debug
    --disable-programs --disable-doc --disable-avdevice --disable-avfilter
    --disable-autodetect --disable-network --disable-everything
    "--enable-decoder=h264,aac" "--enable-parser=h264,aac"
    --enable-demuxer=mov --enable-protocol=file --enable-swscale --enable-swresample
)
if ! command -v nasm >/dev/null; then
    flags+=(--disable-x86asm)
fi
if [[ $1 == windows ]]; then
    cross=x86_64-w64-mingw32-
    backend=-DUNICODE
    libs="-lgdi32 -lwinmm -lshell32 -luser32"
    # POSIX MinGW resolves clock_gettime and nanosleep through winpthreads.
    download https://raw.githubusercontent.com/mingw-w64/mingw-w64/v13.0.0/mingw-w64-libraries/winpthreads/COPYING \
        63263614cdd29f2f93cba85e992f041b31f9fc7b4033692f31269489a8a1b177 winpthreads.txt
    flags+=(--enable-cross-compile --target-os=mingw32 --arch=x86_64
            --cross-prefix="$cross" --disable-pthreads --enable-w32threads
            --extra-ldflags=-static-libgcc --extra-libs=-l:libwinpthread.a)
fi

make -C ray/src -j"$jobs" CC="${cross}gcc" AR="${cross}ar" \
    CFLAGS="-O2 -std=gnu99 -fno-strict-aliasing -DPLATFORM_DESKTOP_GLFW -DGRAPHICS_API_OPENGL_33 $backend"
pc="$prefix/lib/pkgconfig"
licenses="$prefix/licenses"
mkdir -p "$pc" "$prefix/include" "$licenses"
cp ray/src/libraylib.a "$prefix/lib/"
cp ray/src/{raylib,raymath,rlgl}.h "$prefix/include/"
# Static-only install: ordinary pkg-config consumers also need the system libs.
cat > "$pc/raylib.pc" <<EOF
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include

Name: raylib
Description: raylib with bundled GLFW
Version: 6.2.0
Libs: -L\${libdir} -lraylib $libs
Cflags: -I\${includedir}
EOF

# Stage at install time so avcodec_configuration() contains no builder paths.
(
    cd ff
    ./configure "${flags[@]}"
    make -j"$jobs"
    make install-libs install-headers DESTDIR="$prefix"
)
sed -i -e "s|^prefix=.*|prefix=\${pcfiledir}/../..|" \
       -e "s|^libdir=.*|libdir=\${prefix}/lib|" \
       -e "s|^includedir=.*|includedir=\${prefix}/include|" \
       "$pc"/lib{avcodec,avformat,avutil,swscale,swresample}.pc

cp ray/LICENSE "$licenses/raylib.txt"
cp ray/src/external/glfw/LICENSE.md "$licenses/GLFW.txt"
cp ff/COPYING.LGPLv2.1 "$licenses/FFmpeg-LGPL-2.1.txt"
cp ff/LICENSE.md "$licenses/FFmpeg-LICENSE.md"
if [[ $1 == windows ]]; then
    cp winpthreads.txt "$licenses/"
fi
# Retain the bundled components' own notices from the pinned source trees.
(
    cd ray/src/external
    head -n 20 dirent.h
    sed -n '45,53p' jar_mod.h
    head -n 12 jar_xm.h
    head -n 4 qoa.h qoi.h
    for file in cgltf*.h dr_*.h fix_win32_compatibility.h glad.h m3d.h miniaudio.h \
                par_shapes.h qoaplay.c sdefl.h sinfl.h stb_* tinyobj_loader_c.h vox_loader.h; do
        printf '\n%s\n' "$file"
        sed -n '/Copyright [(0-9]/,/\(SOFTWARE\|MATERIALS\)\.$/p' "$file"
    done
) > "$licenses/raylib-components.txt"
(
    cd ff/libavutil
    head -n 22 avsscanf.c
    head -n 46 fixed_dsp.c
    head -n 50 uuid.c
    sed -n '/Boost Software License - Version/,/DEALINGS IN THE SOFTWARE\./p' mathematics.c
) > "$licenses/FFmpeg-components.txt"
cat > "$licenses/dependencies.txt" <<EOF
raylib 6.2 (zlib/libpng), including GLFW
Source: $ray_url
SHA-256: $ray_sha

This software uses unmodified shared libraries from FFmpeg 8.1.4,
copyright the FFmpeg developers, under the GNU LGPL version 2.1 or later.
Source: $ff_url
SHA-256: $ff_sha
./configure ${flags[*]}
make
make install-libs install-headers DESTDIR=/your/prefix
EOF
