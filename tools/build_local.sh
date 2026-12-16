#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build and install Lucent UI on macOS or Linux, without installing anything system-wide.
#
#   sh tools/build_local.sh            build + install into your FreeCAD user folders
#   sh tools/build_local.sh --no-install
#
# Needs: curl, and on macOS the Xcode Command Line Tools (xcode-select --install).
# Downloads micromamba and conda-forge's Qt (the Qt FreeCAD's own packages use) into
# .lucent-build/ inside the repository; delete that folder to clean up.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK="$ROOT/.lucent-build"
QT_VERSION="${QT_VERSION:-6.5.3}"
INSTALL=1
[ "${1:-}" = "--no-install" ] && INSTALL=0

case "$(uname -s)-$(uname -m)" in
    Darwin-arm64)  PLAT=osx-arm64;  TAG=darwin-arm64 ;;
    Darwin-x86_64) PLAT=osx-64;     TAG=darwin-x86_64 ;;
    Linux-x86_64)  PLAT=linux-64;   TAG=linux-x86_64 ;;
    Linux-aarch64) PLAT=linux-aarch64; TAG=linux-aarch64 ;;
    *) echo "unsupported platform: $(uname -s)-$(uname -m)" >&2; exit 1 ;;
esac

mkdir -p "$WORK"
MM="$WORK/bin/micromamba"
if [ ! -x "$MM" ]; then
    echo "==> downloading micromamba ($PLAT)"
    curl -Ls "https://micro.mamba.pm/api/micromamba/$PLAT/latest" | tar -xj -C "$WORK" bin/micromamba
fi

ENV="$WORK/env"
if [ ! -d "$ENV" ]; then
    echo "==> creating build environment (Qt $QT_VERSION from conda-forge)"
    EXTRA=""
    [ "$PLAT" = "linux-64" ] && EXTRA="libgl-devel libopengl-devel libglx-devel libegl-devel"
    MAMBA_ROOT_PREFIX="$WORK/root" "$MM" create -y -q -p "$ENV" -c conda-forge \
        "qt6-main=$QT_VERSION" cmake ninja python cxx-compiler $EXTRA
fi

echo "==> building"
export MAMBA_ROOT_PREFIX="$WORK/root"
set +u  # activation scripts read unset variables
eval "$("$MM" shell hook -s posix)"
micromamba activate "$ENV"
set -u
HOST=""
case "$PLAT" in osx-*) HOST="-DQT_HOST_PATH=$ENV" ;; esac
cmake -S "$ROOT" -B "$WORK/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$ENV" $HOST
cmake --build "$WORK/build"

echo "==> quick check: load the plugin and render the widget gallery"
QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH="$WORK/build/plugins" \
    "$WORK/build/tools/gallery/lucent_gallery" --factory --shot "$WORK/gallery.png"
echo "    gallery screenshot: $WORK/gallery.png"

python "$ROOT/tools/stage_addon.py" --build "$WORK/build" --out "$WORK/dist" --tag "$TAG"

if [ "$INSTALL" = 1 ]; then
    echo "==> installing"
    cp "$ROOT/installer/install.sh" "$WORK/dist/install.sh"
    sh "$WORK/dist/install.sh"
else
    echo "Addon staged in $WORK/dist/LucentUI"
fi
