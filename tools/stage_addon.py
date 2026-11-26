#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Assemble a ready-to-copy FreeCAD addon folder.

    python3 tools/stage_addon.py --build build --out dist

Produces dist/LucentUI/ with the Python loader, fonts and the compiled style plugin
placed in plugins/<sys.platform>-<machine>/styles/. Copy that folder into
<FreeCAD user data dir>/Mod/ (the per-OS installers do exactly this).
"""
import argparse
import glob
import os
import platform
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default=os.path.join(ROOT, "build"))
    ap.add_argument("--out", default=os.path.join(ROOT, "dist"))
    ap.add_argument("--tag", default="{}-{}".format(sys.platform, platform.machine()),
                    help="platform folder name (default: %(default)s)")
    args = ap.parse_args()

    libs = [p for p in glob.glob(os.path.join(args.build, "plugins", "styles", "*lucentstyle*"))
            if os.path.splitext(p)[1] in (".so", ".dll", ".dylib")]
    if not libs:
        sys.exit("style plugin not found in {}/plugins/styles - build first".format(args.build))

    dest = os.path.join(args.out, "LucentUI")
    if os.path.isdir(dest):
        shutil.rmtree(dest)
    shutil.copytree(os.path.join(ROOT, "addon", "LucentUI"), dest,
                    ignore=shutil.ignore_patterns("__pycache__", "*.pyc", ".cache"))
    styles = os.path.join(dest, "plugins", args.tag, "styles")
    os.makedirs(styles)
    for lib in libs:
        shutil.copy2(lib, styles)
    print("staged", dest)


if __name__ == "__main__":
    main()
