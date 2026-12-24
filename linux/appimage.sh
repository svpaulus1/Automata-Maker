#!/usr/bin/env bash
#------------------------------------------------------------------------------
# Packages a finished build as an AppImage, a single file with Qt inside:
#
#   linux/appimage.sh [build folder]
#
# The result, in the "package" folder of the build, runs on Linux systems that
# are at least as new as the one it was built on.
#------------------------------------------------------------------------------
set -euo pipefail

source=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "${1:-$source/build}" && pwd)
app=$build/AppDir
tools=$build/appimage-tools
mkdir -p "$tools" "$build/package"

cached() { sed -n "s/^$1:[A-Z]*=//p" "$build/CMakeCache.txt"; }
version=$(cached CMAKE_PROJECT_VERSION)

# The packaging tools, in fixed versions with their SHA-256 checksums
fetch()
{
    local file=$tools/$1-x86_64.AppImage
    if [ ! -e "$file" ]; then
        curl -fsSL -o "$file" "https://github.com/linuxdeploy/$1/releases/download/$2/$1-x86_64.AppImage"
    fi
    echo "$3  $file" | sha256sum --check --quiet
    chmod +x "$file"
}
fetch linuxdeploy 1-alpha-20251107-1 \
      c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
fetch linuxdeploy-plugin-qt 1-alpha-20250213-1 \
      15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724

# The qmake of the Qt that the app was built with tells the tools where Qt is.
QMAKE=$(cached Qt6_DIR)/../../../bin/qmake
[ -x "$QMAKE" ] || QMAKE=$(command -v qmake6)
export QMAKE

rm -rf "$app"
install -Dm644 -t "$app/usr/share/doc/automata-maker" "$source/LICENSE"
install -Dm644 -t "$app/usr/share/doc/automata-maker/licenses" "$source"/licenses/*

export PATH=$tools:$PATH
export APPIMAGE_EXTRACT_AND_RUN=1               # works without FUSE
export LINUXDEPLOY_OUTPUT_VERSION=$version
export LDAI_OUTPUT=$build/package/AutomataMaker-$version-linux-x86_64.AppImage
linuxdeploy-x86_64.AppImage --appdir "$app" \
    --executable "$build/AutomataMaker" \
    --desktop-file "$source/linux/automata-maker.desktop" \
    --icon-file "$source/linux/automata-maker.svg" \
    --plugin qt --output appimage
