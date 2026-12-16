#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 1 || $1 != /* || ! -f $1 || ! -x $1 ]]; then
    echo "Usage: bash $0 ABS_APPIMAGE (must be executable)" >&2
    exit 2
fi
image=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
unset LD_LIBRARY_PATH LD_PRELOAD APPIMAGE_EXTRACT_AND_RUN
export LC_ALL=C TOWN_SAVE_PATH="$work/layout.v1" TMPDIR="$work"
mkdir "$work/other directory"
cd "$work"
timeout 120 "$image" --appimage-extract > /dev/null
app=$work/squashfs-root
cd "$work/other directory"

# ldd includes transitive dependencies. Never accept host FFmpeg or raylib.
ldd "$app/usr/bikini-bottom" | tee "$work/deps"
awk -v lib="$app/usr/lib/" '
    /not found/ || $1 ~ /^libraylib\.so/ { bad = 1 }
    $1 ~ /^lib(avcodec|avformat|avutil|swresample|swscale|avfilter|avdevice|postproc)\.so/ {
        if (!index($0, "=> " lib)) bad = 1
    }
    END { exit bad }
' "$work/deps" || { echo "Missing or unbundled dependencies" >&2; exit 1; }

timeout 120 "$image" --appimage-extract-and-run --smoke-test
timeout 120 "$app/AppRun" --smoke-test
rm "$app/usr/assets/moves-in/shared/video/1_intro.m4v"
status=0
timeout 120 "$app/AppRun" --smoke-test || status=$?
if (( status == 0 || status >= 124 )); then
    echo "Expected clean rejection of missing intro; got status $status" >&2
    exit 1
fi
echo "AppImage smoke passed; missing intro rejected (status $status)"
