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
timeout 120 "$app/AppRun" --smoke-test | tee "$work/smoke"
if ! grep -Fxq 'Smoke test: decoded video and audio from 7 movies' "$work/smoke"; then
    echo "Player builds must decode all seven movies" >&2
    exit 1
fi

check_bad_media() {
    local name=$1 reason=missing status=0
    local path="$app/usr/$name"
    mv "$path" "$work/original"
    if [[ ${2-} == damage ]]; then
        reason="SHA-256 mismatch"
        cp "$work/original" "$path"
        # Replace the R in RIG1 without changing the file size.
        printf X | dd of="$path" conv=notrunc status=none
    fi
    timeout 120 "$app/AppRun" --smoke-test > "$work/smoke" 2>&1 || status=$?
    mv -f "$work/original" "$path"
    if (( status != 1 )) || ! grep -Fx "Smoke test: media $reason: $name" "$work/smoke"; then
        cat "$work/smoke" >&2
        echo "Expected rejection of $name ($reason); got status $status" >&2
        exit 1
    fi
}

check_bad_media assets/moves-in/shared/video/1_intro.m4v
check_bad_media assets/moves-in/shared/frames/building/PerfumeShop.png
check_bad_media assets/desktop/rigs/manray.rig damage
echo "AppImage smoke passed; missing and damaged media rejected"
