#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Builds the per-OS installers from an assembled addon folder.
#
#   sh installer/build_installers.sh dist/LucentUI out/
#
# The addon folder must contain plugins/<platform>/styles/<library> for the platforms to
# package. Each installer only carries its own platform's binaries.
#   linux-*   -> LucentUI-<version>-linux-<arch>.run   (needs makeself)
#   win32-*   -> LucentUI-<version>-windows-setup.exe  (needs makensis; works on Linux too)
#   darwin-*  -> LucentUI-<version>-macos.pkg          (needs pkgbuild, i.e. macOS)
set -eu

ADDON=$(cd "$1" && pwd)
OUT=$(mkdir -p "$2" && cd "$2" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
VERSION=$(sed -n 's:.*<version>\(.*\)</version>.*:\1:p' "$ADDON/package.xml" | head -n1)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# Copies the addon to $2/LucentUI keeping only plugin folders matching $1 (glob prefix).
stage() {
    mkdir -p "$2"
    cp -R "$ADDON" "$2/LucentUI"
    rm -rf "$2/LucentUI/.cache"
    for p in "$2/LucentUI/plugins"/*; do
        case "$(basename "$p")" in
            $1*) ;;
            *) rm -rf "$p" ;;
        esac
    done
}

has() { ls -d "$ADDON/plugins/$1"* >/dev/null 2>&1; }

if has linux- && command -v makeself >/dev/null; then
    for p in "$ADDON/plugins"/linux-*; do
        tag=$(basename "$p")
        d="$WORK/$tag"
        stage "$tag" "$d"
        cp "$HERE/install.sh" "$d/"
        makeself --quiet --nox11 "$d" "$OUT/LucentUI-$VERSION-$tag.run" \
            "Lucent UI $VERSION for FreeCAD" ./install.sh
        echo "built $OUT/LucentUI-$VERSION-$tag.run"
    done
fi

if has win32- && command -v makensis >/dev/null; then
    d="$WORK/windows"
    stage win32- "$d"
    makensis -V2 -DVERSION="$VERSION" -DPAYLOAD="$d" \
        -DOUTFILE="$OUT/LucentUI-$VERSION-windows-setup.exe" "$HERE/windows/lucent.nsi"
    echo "built $OUT/LucentUI-$VERSION-windows-setup.exe"
fi

if has darwin- && command -v pkgbuild >/dev/null; then
    d="$WORK/macos-scripts"
    stage darwin- "$d"
    cp "$HERE/install.sh" "$HERE/macos/postinstall" "$d/"
    pkgbuild --nopayload --scripts "$d" --identifier org.lucentui.freecad \
        --version "$VERSION" "$OUT/LucentUI-$VERSION-macos.pkg"
    echo "built $OUT/LucentUI-$VERSION-macos.pkg"
fi
