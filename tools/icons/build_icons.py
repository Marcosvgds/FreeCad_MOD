#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Build the Lucent icon templates shipped in addon/LucentUI/icons.

    python3 tools/icons/build_icons.py --freecad-src ../FreeCAD/src --phosphor PATH/assets/duotone

1. converts FreeCAD's own icons of the supported modules with duotone.py;
2. replaces generic commands (open, save, undo, ...) with Phosphor duotone icons
   (generic_map.json);
3. leaves out FreeCAD's branding (logo, splash), which must stay unchanged.
"""
import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import duotone  # noqa: E402
import phosphor  # noqa: E402

# Order matters: the first file with a given name wins (FreeCAD looks icons up by name).
MODULE_DIRS = [
    "Gui/Icons",
    "Mod/PartDesign/Gui/Resources/icons",
    "Mod/Part/Gui/Resources/icons",
    "Mod/Sketcher/Gui/Resources/icons",
]
EXCLUDE = {"freecad", "freecad-doc", "freecadsplash", "AddonManager"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--freecad-src", required=True, help="FreeCAD source tree: the 'src' folder")
    ap.add_argument("--phosphor", required=True, help="@phosphor-icons/core assets/duotone folder")
    ap.add_argument("--out", default=os.path.join(HERE, "..", "..", "addon", "LucentUI", "icons"))
    args = ap.parse_args()

    out = os.path.abspath(args.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)

    sources = [os.path.join(args.freecad_src, d) for d in MODULE_DIRS]
    seen, ok = set(), 0
    for src in duotone.collect(sources):
        name = os.path.basename(src)
        if name in seen or os.path.splitext(name)[0] in EXCLUDE:
            continue
        seen.add(name)
        try:
            duotone.convert_file(src, os.path.join(out, name))
            ok += 1
        except Exception as exc:
            print("FAILED", src, exc, file=sys.stderr)
    print("converted", ok, "FreeCAD icons")
    phosphor.main(["phosphor.py", args.phosphor, out])
    print("total", len([n for n in os.listdir(out) if n.endswith(".svg")]), "icons in", out)


if __name__ == "__main__":
    main()
