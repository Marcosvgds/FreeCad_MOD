#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Lucent UI installer for Linux and macOS (no root needed).
#
#   sh install.sh               install / update
#   sh install.sh --uninstall   remove
#
# Copies the LucentUI folder (next to this script) into the "Mod" folder of every
# FreeCAD user data directory found, including the per-version ones (v1-1, v26-3, ...).
# Nothing in the FreeCAD installation itself is touched.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SRC="$HERE/LucentUI"
ACTION=install
[ "${1:-}" = "--uninstall" ] && ACTION=uninstall

say() { printf '%s\n' "$*"; }

bases() {
    case "$(uname -s)" in
        Darwin)
            say "$HOME/Library/Application Support/FreeCAD"
            ;;
        *)
            say "${XDG_DATA_HOME:-$HOME/.local/share}/FreeCAD"
            say "$HOME/.var/app/org.freecad.FreeCAD/data/FreeCAD"   # Flatpak
            say "$HOME/snap/freecad/common/.local/share/FreeCAD"    # Snap
            say "$HOME/.FreeCAD"                                    # FreeCAD 0.x
            ;;
    esac
}

# Prints one "Mod" directory per line.
mod_dirs() {
    bases | while IFS= read -r base; do
        [ -d "$base" ] || continue
        say "$base/Mod"
        for v in "$base"/v*; do
            [ -d "$v" ] && say "$v/Mod"
        done
    done
}

if [ "$ACTION" = install ] && [ ! -f "$SRC/InitGui.py" ]; then
    say "error: LucentUI folder not found next to this script ($SRC)" >&2
    exit 1
fi

found=0
tmp=$(mktemp)
mod_dirs > "$tmp"
while IFS= read -r mod; do
    found=1
    target="$mod/LucentUI"
    if [ "$ACTION" = uninstall ]; then
        if [ -d "$target" ]; then
            rm -rf "$target"
            say "removed  $target"
        fi
    else
        mkdir -p "$mod"
        rm -rf "$target.new"
        cp -R "$SRC" "$target.new"
        rm -rf "$target"
        mv "$target.new" "$target"
        say "installed $target"
    fi
done < "$tmp"
rm -f "$tmp"

if [ "$found" = 0 ]; then
    say "No FreeCAD user data folder was found. Start FreeCAD once, close it, and run this installer again." >&2
    exit 2
fi
if [ "$ACTION" = install ]; then
    say ""
    say "Done. Start (or restart) FreeCAD. The new icons appear after a second restart."
    say "Settings: Edit > Preferences > Lucent UI."
else
    say ""
    say "Done. FreeCAD's own theme comes back the next time it starts."
fi
