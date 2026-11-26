# SPDX-License-Identifier: LGPL-2.1-or-later
"""Lucent icon theme: turns the bundled icon templates into real SVG files.

The templates in ``icons/`` use sentinel colours (tokens). This module writes a
coloured copy for the current appearance and accent colour into a cache folder and
points FreeCAD's external icon theme at it (``Preferences/Bitmaps/ExternalTheme``).

FreeCAD reads the icon theme settings when it starts, so a change of appearance or
accent applies to icons at the next start.

No FreeCAD import here, so the module can also be used from build tools.
"""

import hashlib
import os
import shutil

# Must match tools/icons/duotone.py
TOKENS = {
    "FG": "#0f0f01",
    "ACC": "#0f0f02",
    "RED": "#0f0f03",
    "GRN": "#0f0f04",
    "SRF": "#0f0f05",
    "ORG": "#0f0f06",
}

# Apple system colours (HIG), light / dark variants.
PALETTES = {
    False: {"FG": "#2c2c2e", "RED": "#ff3b30", "GRN": "#34c759", "SRF": "#ffffff", "ACC": "#007aff", "ORG": "#ff9500"},
    True: {"FG": "#ebebf0", "RED": "#ff453a", "GRN": "#30d158", "SRF": "#48484a", "ACC": "#0a84ff", "ORG": "#ff9f0a"},
}

CACHE_VERSION = "1"


def palette(dark, accent=None):
    pal = dict(PALETTES[bool(dark)])
    if accent and accent.startswith("#") and len(accent) in (4, 7):
        pal["ACC"] = accent.lower()
    return pal


def colorize(svg_text, pal):
    for token, sentinel in TOKENS.items():
        svg_text = svg_text.replace(sentinel, pal[token])
    return svg_text


def template_dir(addon_dir):
    return os.path.join(addon_dir, "icons")


def _fingerprint(src, pal):
    h = hashlib.sha1()
    h.update(CACHE_VERSION.encode())
    for k in sorted(pal):
        h.update("{}={};".format(k, pal[k]).encode())
    names = sorted(os.listdir(src))
    h.update(str(len(names)).encode())
    for n in names:
        st = os.stat(os.path.join(src, n))
        h.update("{}:{}:{};".format(n, st.st_size, int(st.st_mtime)).encode())
    return h.hexdigest()[:12]


def build_theme(src, cache_root, dark, accent=None, keep=()):
    """Writes the coloured theme (if not cached yet) and returns its folder.

    Other generated themes in ``cache_root`` are deleted, except those listed in
    ``keep`` (e.g. the theme FreeCAD loaded at start-up, which it keeps reading
    lazily until it restarts)."""
    pal = palette(dark, accent)
    key = _fingerprint(src, pal)
    out = os.path.join(cache_root, "icons-" + key)
    marker = os.path.join(out, ".complete")
    keep = {os.path.normpath(k) for k in keep if k}
    if os.path.isfile(marker):
        _cleanup(cache_root, out, keep)
        return out
    tmp = out + ".tmp"
    if os.path.isdir(tmp):
        shutil.rmtree(tmp, ignore_errors=True)
    os.makedirs(tmp)
    for name in os.listdir(src):
        if not name.lower().endswith(".svg"):
            continue
        with open(os.path.join(src, name), encoding="utf-8") as f:
            data = f.read()
        with open(os.path.join(tmp, name), "w", encoding="utf-8") as f:
            f.write(colorize(data, pal))
    open(os.path.join(tmp, ".complete"), "w").close()
    if os.path.isdir(out):
        shutil.rmtree(out, ignore_errors=True)
    os.replace(tmp, out)
    _cleanup(cache_root, out, keep)
    return out


def _cleanup(cache_root, current, keep):
    for other in os.listdir(cache_root):
        path = os.path.normpath(os.path.join(cache_root, other))
        if other.startswith("icons-") and path != os.path.normpath(current) and path not in keep:
            shutil.rmtree(path, ignore_errors=True)
