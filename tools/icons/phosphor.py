#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Create Lucent templates for generic commands from Phosphor duotone icons (MIT).

    python3 phosphor.py PHOSPHOR_DUOTONE_DIR OUT_DIR [generic_map.json]

PHOSPHOR_DUOTONE_DIR is assets/duotone of the npm package @phosphor-icons/core.
Each Phosphor duotone icon has a soft layer (opacity 0.2) and a main layer; both are
mapped to Lucent colour tokens according to the role in generic_map.json.
"""
import json
import os
import re
import sys

from duotone import TOKENS

ROLES = {
    "n": ("FG", "FG", 0.16),
    "a": ("FG", "ACC", 0.40),
    "r": ("RED", "RED", 0.22),
    "g": ("GRN", "GRN", 0.22),
    "o": ("ORG", "ORG", 0.25),
}


def convert(src, role):
    main, soft, soft_op = ROLES[role]
    s = open(src, encoding="utf-8").read()
    s = s.replace(' fill="currentColor"', "")
    s = re.sub(r'<path d="([^"]+)" opacity="0\.2"/>',
               lambda m: '<path d="{}" fill="{}" fill-opacity="{}"/>'.format(m.group(1), TOKENS[soft], soft_op), s)
    s = re.sub(r'<path d="([^"]+)"/>',
               lambda m: '<path d="{}" fill="{}"/>'.format(m.group(1), TOKENS[main]), s)
    # FreeCAD rasterises at 64x64; give an explicit size like the original icons.
    s = s.replace("<svg ", '<svg width="64" height="64" ', 1)
    return s


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    src_dir, out = argv[1], argv[2]
    mp = argv[3] if len(argv) > 3 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "generic_map.json")
    mapping = {k: v for k, v in json.load(open(mp)).items() if not k.startswith("_")}
    os.makedirs(out, exist_ok=True)
    for name, (icon, role) in mapping.items():
        src = os.path.join(src_dir, icon + "-duotone.svg")
        with open(os.path.join(out, name + ".svg"), "w", encoding="utf-8") as f:
            f.write(convert(src, role))
    print("wrote {} generic icons -> {}".format(len(mapping), out))


if __name__ == "__main__":
    main(sys.argv)
