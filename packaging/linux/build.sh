#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 3 || $1 != /* || $2 != /* || ! $3 =~ ^[0-9][0-9A-Za-z.+-]*$ ]]; then
    echo "Usage: bash $0 ABS_STAGE ABS_DIST VERSION" >&2
    exit 2
fi
stage=$(realpath -e "$1")
dist=$2
version=$3
image=BikiniBottom-linux-x86_64.AppImage
icon=$stage/assets/desktop/bikini-bottom.png
for item in bikini-bottom lib assets licenses controls.txt credits.txt manifest.json; do
    if [[ ! -e $stage/$item ]]; then
        echo "Missing staged item: $item" >&2
        exit 1
    fi
done

mkdir -p "$dist"
dist=$(realpath "$dist")
if [[ $dist/ == "$stage/"* ]]; then
    echo "Output directory must be outside the staged payload" >&2
    exit 2
fi
work=$(mktemp -d "$dist/.appimage.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
app=$work/AppDir
mkdir "$app"
cp -a "$stage" "$app/usr"
chmod 755 "$app/usr/bikini-bottom"
cat > "$app/AppRun" <<'EOF'
#!/bin/sh
set -eu
self=$(readlink -f "$0")
exec "${self%/*}/usr/bikini-bottom" "$@"
EOF
chmod 755 "$app/AppRun"
cat > "$app/bikini-bottom.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Bikini Bottom
Exec=bikini-bottom
Icon=bikini-bottom
Categories=Game;Simulation;
Terminal=false
X-AppImage-Version=$version
EOF
cp "$icon" "$app/bikini-bottom.png"
ln -s bikini-bottom.png "$app/.DirIcon"

# Official type 2 runtime. A local mirror must pass the same release digest.
sha=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
if [[ -n ${APPIMAGE_RUNTIME:-} ]]; then
    cp "$APPIMAGE_RUNTIME" "$work/runtime"
else
    curl -fsSL --retry 3 -o "$work/runtime" \
        https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
fi
cd "$work"
echo "$sha  runtime" | sha256sum -c -
mksquashfs AppDir payload -noappend -all-root -no-xattrs -no-progress -comp zstd
cat runtime payload > "$image"
chmod 755 "$image"
sha256sum "$image"
stat -c '%n: %s bytes' "$image"
mv -f "$image" "$dist/$image"
