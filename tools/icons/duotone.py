#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Convert FreeCAD's Tango-style SVG icons into Lucent "duotone" icon templates.

The geometry of every icon is kept (so commands stay recognisable); only the
painting changes:

* gradients are flattened, glossy highlights, drop shadows and blur filters removed;
* dark outlines become the label colour (token FG) with round joins/caps;
* the colour roles of FreeCAD's icon language are kept, mapped onto a small palette:

  ============================  ====================================
  original (Tango)              Lucent token
  ============================  ====================================
  yellow / orange faces         ACC  (accent) translucent fill  -> "what the tool creates"
  blue / grey faces             FG   at low opacity            -> neutral existing geometry
  red lines / faces             RED  (Apple systemRed)
  green arrows / faces          GRN  (Apple systemGreen)
  white "paper" surfaces        SRF  (surface colour)
  ============================  ====================================

The output still contains the tokens as sentinel colours (see TOKENS). They are
replaced by real colours at run time (light/dark appearance, user accent) by
addon/LucentUI/lucent_icons.py.

    python3 duotone.py OUT_DIR SVG_OR_DIR [SVG_OR_DIR ...]
"""
import colorsys
import copy
import os
import re
import sys

from lxml import etree

SVG_NS = "http://www.w3.org/2000/svg"
XLINK_NS = "http://www.w3.org/1999/xlink"
NS = {"svg": SVG_NS, "xlink": XLINK_NS}

TOKENS = {
    "FG": "#0f0f01",
    "ACC": "#0f0f02",
    "RED": "#0f0f03",
    "GRN": "#0f0f04",
    "SRF": "#0f0f05",
    "ORG": "#0f0f06",
}

SHAPES = {"path", "rect", "circle", "ellipse", "line", "polyline", "polygon", "text", "tspan", "flowRoot"}
CONTAINERS = {"g", "svg", "a", "switch"}
INHERITED = ("fill", "fill-opacity", "stroke", "stroke-opacity", "stroke-width", "color")
OUTLINE_SCALE = 1.15

NAMED = {
    "black": (0, 0, 0), "white": (255, 255, 255), "red": (255, 0, 0), "green": (0, 128, 0),
    "blue": (0, 0, 255), "yellow": (255, 255, 0), "gray": (128, 128, 128), "grey": (128, 128, 128),
}


def local(tag):
    return tag.split("}", 1)[1] if isinstance(tag, str) and "}" in tag else tag


# ------------------------------------------------------------------------------ styles
def parse_style(s):
    out = {}
    for part in (s or "").split(";"):
        if ":" in part:
            k, v = part.split(":", 1)
            out[k.strip()] = v.strip()
    return out


def style_str(d):
    return ";".join("{}:{}".format(k, v) for k, v in d.items())


CSS_RULES = []   # [(selectors, props)] of the file being converted


def parse_css(text):
    rules = []
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    for sel, body in re.findall(r"([^{}]+)\{([^{}]*)\}", text):
        sels = [x.strip() for x in sel.split(",") if x.strip()]
        rules.append((sels, parse_style(body)))
    return rules


def css_matches(sel, el):
    tag = local(el.tag)
    classes = set((el.get("class") or "").split())
    m = re.fullmatch(r"([a-zA-Z]*)((?:\.[\w-]+)*)", sel)
    if not m:
        return False
    t, cls = m.group(1), [c for c in m.group(2).split(".") if c]
    return (not t or t == tag) and all(c in classes for c in cls) and (t or cls)


def own_props(el):
    props = {}
    for k in INHERITED + ("opacity", "filter", "display"):
        v = el.get(k)
        if v is not None:
            props[k] = v
    for sels, body in CSS_RULES:
        if any(css_matches(sel, el) for sel in sels):
            props.update(body)
    props.update({k: v for k, v in parse_style(el.get("style")).items()})
    return props


def parse_color(v):
    """Returns (r, g, b) 0..255 or None."""
    if not v:
        return None
    v = v.strip().lower()
    if v.startswith("#"):
        h = v[1:]
        if len(h) == 3:
            h = "".join(c * 2 for c in h)
        if len(h) >= 6:
            try:
                return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
            except ValueError:
                return None
    m = re.match(r"rgb\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", v)
    if m:
        return tuple(int(x) for x in m.groups())
    return NAMED.get(v)


def fnum(v, default=1.0):
    try:
        return float(str(v).replace("px", ""))
    except (TypeError, ValueError):
        return default


# ------------------------------------------------------------------------------ gradients
class Paint:
    def __init__(self, rgb, opacity, radial=False):
        self.rgb, self.opacity, self.radial = rgb, opacity, radial


def gradient_paint(root, gid, depth=0):
    el = root.find(".//*[@id='{}']".format(gid))
    if el is None or depth > 8:
        return None
    stops = el.findall("svg:stop", NS)
    if not stops:
        href = el.get("{%s}href" % XLINK_NS) or el.get("href")
        if href and href.startswith("#"):
            p = gradient_paint(root, href[1:], depth + 1)
            if p is not None:
                p.radial = local(el.tag) == "radialGradient" or p.radial
            return p
        return None
    cols, ops = [], []
    for st in stops:
        sp = parse_style(st.get("style"))
        c = parse_color(sp.get("stop-color", st.get("stop-color", "#000")))
        o = fnum(sp.get("stop-opacity", st.get("stop-opacity", 1)))
        if c is not None:
            cols.append(c)
            ops.append(o)
    if not cols:
        return None
    # weight colours by opacity, so a gradient fading to transparent keeps its hue
    wsum = sum(ops) or 1.0
    rgb = tuple(sum(c[i] * o for c, o in zip(cols, ops)) / wsum for i in range(3))
    return Paint(rgb, sum(ops) / len(ops), local(el.tag) == "radialGradient")


def resolve_paint(root, value, props):
    if value is None or value == "none":
        return None
    if value == "currentColor":
        value = props.get("color", "#000")
    m = re.match(r"url\(#([^)]+)\)", value)
    if m:
        return gradient_paint(root, m.group(1))
    c = parse_color(value)
    return Paint(c, 1.0) if c else None


# ------------------------------------------------------------------------------ roles
def hsl(rgb):
    r, g, b = (x / 255.0 for x in rgb)
    h, l, s = colorsys.rgb_to_hls(r, g, b)
    return h * 360.0, s, l


def family(rgb):
    h, s, l = hsl(rgb)
    if s < 0.18:
        return "gray"
    if h < 18 or h >= 340:
        return "red"
    if h < 48:
        return "orange"
    if h < 72:
        return "yellow"
    if h < 170:
        return "green"
    if h < 265:
        return "blue"
    return "purple"


def fill_role(p):
    """-> (token, opacity factor) or None to drop the fill."""
    h, s, l = hsl(p.rgb)
    fam = family(p.rgb)
    if p.radial and l < 0.35 and p.opacity < 0.75:
        return None                                  # soft shadow
    if l < 0.24:
        return ("FG", 1.0)                           # black glyphs
    if fam == "gray":
        if l > 0.88:
            return None if p.opacity < 0.85 else ("SRF", 1.0)   # gloss vs paper
        if l < 0.42:
            return ("FG", 0.85)
        return ("FG", 0.14)
    if fam in ("yellow", "orange"):
        return ("ACC", 0.38)
    if fam == "red":
        return ("RED", 0.42)
    if fam == "green":
        return ("GRN", 0.45)
    return ("FG", 0.14)                              # blue / purple: neutral geometry


def stroke_role(p):
    h, s, l = hsl(p.rgb)
    fam = family(p.rgb)
    if fam == "red" and s > 0.5 and 0.33 <= l <= 0.78:
        return ("RED", 1.0)
    if fam == "green" and s > 0.4 and 0.3 <= l <= 0.75:
        return ("GRN", 1.0)
    if l < 0.47:
        return ("FG", 1.0)                           # outlines (any hue)
    if fam == "gray" and l < 0.62:
        return ("FG", 0.55)
    if fam in ("yellow", "orange") and s > 0.6 and l < 0.6:
        return ("ACC", 1.0)
    if fam == "gray" and l > 0.97 and p.opacity > 0.95:
        return ("SRF", 1.0)                          # pure white glyph drawn on a badge
    return None                                      # light inner highlight


# ------------------------------------------------------------------------------ conversion
def convert_tree(root):
    global CSS_RULES
    CSS_RULES = []
    for st in root.iter("{%s}style" % SVG_NS):
        CSS_RULES += parse_css(st.text or "")
    # drop metadata and editor cruft
    for el in list(root.iter()):
        if not isinstance(el.tag, str):
            continue
        t = local(el.tag)
        if t in ("metadata", "namedview") or "sodipodi" in el.tag or "inkscape" in el.tag:
            parent = el.getparent()
            if parent is not None:
                parent.remove(el)

    skip_roots = set()
    for el in root.iter():
        if isinstance(el.tag, str) and local(el.tag) in ("defs", "clipPath", "mask", "pattern", "symbol", "marker"):
            skip_roots.add(el)

    def walk(el, inherited):
        if el in skip_roots:
            return
        props = dict(inherited)
        mine = own_props(el)
        props.update({k: v for k, v in mine.items() if k in INHERITED})
        t = local(el.tag) if isinstance(el.tag, str) else None
        if t in SHAPES:
            paint_shape(root, el, props, mine)
        elif t in CONTAINERS:
            # colours are pushed down to the leaves; strip them from the group
            st = parse_style(el.get("style"))
            for k in INHERITED:
                st.pop(k, None)
                if k in el.attrib:
                    del el.attrib[k]
            if "filter" in st or el.get("filter"):
                st.pop("filter", None)
                el.attrib.pop("filter", None)
            if st:
                el.set("style", style_str(st))
            elif "style" in el.attrib:
                del el.attrib["style"]
        for child in list(el):
            walk(child, props)

    walk(root, {"fill": "#000000", "stroke": "none", "stroke-width": "1", "fill-opacity": "1", "stroke-opacity": "1"})
    merge_double_strokes(root)
    prune(root)
    # gradients / filters / stylesheets are no longer referenced
    for el in list(root.iter()):
        if isinstance(el.tag, str) and local(el.tag) in ("linearGradient", "radialGradient", "filter", "style"):
            el.getparent().remove(el)
    for el in root.iter():
        if isinstance(el.tag, str):
            el.attrib.pop("class", None)


def paint_shape(root, el, props, mine):
    st = parse_style(el.get("style"))
    if "filter" in mine:          # blurred glows / shadows
        el.set("data-lucent-drop", "1")
        return
    for k in INHERITED + ("filter",):
        st.pop(k, None)
        el.attrib.pop(k, None)

    fill = resolve_paint(root, props.get("fill"), props)
    stroke = resolve_paint(root, props.get("stroke"), props)
    fill_op = fnum(props.get("fill-opacity", 1))
    stroke_op = fnum(props.get("stroke-opacity", 1))
    width = fnum(props.get("stroke-width", 1))

    has_fill = has_stroke = False
    if fill is not None:
        role = fill_role(fill)
        if role:
            tok, k = role
            st["fill"] = TOKENS[tok]
            st["fill-opacity"] = "{:.3g}".format(min(1.0, fill_op * fill.opacity * k) if tok != "SRF" else fill_op)
            has_fill = True
    if not has_fill:
        st["fill"] = "none"

    if stroke is not None and width > 0:
        role = stroke_role(stroke)
        if role:
            tok, k = role
            st["stroke"] = TOKENS[tok]
            st["stroke-opacity"] = "{:.3g}".format(min(1.0, stroke_op * stroke.opacity * k))
            w = width * (OUTLINE_SCALE if tok == "FG" else 1.0)
            st["stroke-width"] = "{:.3g}".format(w)
            st["stroke-linejoin"] = "round"
            st["stroke-linecap"] = "round"
            el.set("data-lucent-stroke", tok)
            el.set("data-lucent-width", str(width))
            has_stroke = True
    if not has_stroke and stroke is not None and width > 0:
        # Light stroke dropped as a highlight. If it turns out to be the inner colour of
        # a "pipe" line (merge_double_strokes), this is the colour the line keeps.
        fam = family(stroke.rgb)
        inner = {"gray": "FG", "blue": "ACC", "purple": "ACC", "yellow": "ACC", "orange": "ACC",
                 "red": "RED", "green": "GRN"}[fam]
        el.set("data-lucent-inner", inner)
        el.set("data-lucent-width", str(width))
        el.set("data-lucent-drop", "1")
    if not has_stroke:
        st["stroke"] = "none"
        for k in ("stroke-linejoin", "stroke-linecap", "stroke-dasharray", "stroke-miterlimit"):
            st.pop(k, None)

    if not has_fill and not has_stroke and local(el.tag) not in ("text", "tspan", "flowRoot"):
        el.set("data-lucent-drop", "1")
    el.set("style", style_str(st))


def merge_double_strokes(root):
    """Tango draws coloured lines as a thick dark stroke under a thin coloured one with
    the same path. Keep only the coloured line, a bit thicker."""
    for parent in root.iter():
        kids = [c for c in parent if isinstance(c.tag, str)]
        for a, b in zip(kids, kids[1:]):
            same_shape = a.get("d") and a.get("d") == b.get("d")
            # Pipe lines whose inner path was edited separately: a wide dark stroke directly
            # followed by a thinner light one.
            loose_pipe = (a.get("data-lucent-stroke") == "FG" and b.get("data-lucent-inner")
                          and fnum(a.get("data-lucent-width"), 0) >= 3.5
                          and fnum(b.get("data-lucent-width"), 0) < fnum(a.get("data-lucent-width"), 0))
            if same_shape or loose_pipe or (
                    local(a.tag) == local(b.tag) == "circle"
                    and all(a.get(k) == b.get(k) for k in ("cx", "cy", "r"))):
                ta, tb = a.get("data-lucent-stroke"), b.get("data-lucent-stroke")
                if ta == "FG" and tb is None and b.get("data-lucent-inner"):
                    # "pipe" line: dark wide stroke + light inner stroke -> one medium line
                    # in the inner colour (white -> label colour, blue -> accent, ...)
                    wa = fnum(a.get("data-lucent-width"), 2)
                    sa = parse_style(a.get("style"))
                    sa["stroke-width"] = "{:.3g}".format(max(2.0, wa * 0.55))
                    sa["stroke"] = TOKENS[b.get("data-lucent-inner")]
                    a.set("style", style_str(sa))
                elif ta == "FG" and tb in ("RED", "GRN", "ACC"):
                    wa = fnum(a.get("data-lucent-width"), 2)
                    st = parse_style(b.get("style"))
                    st["stroke-width"] = "{:.3g}".format(max(fnum(st.get("stroke-width"), 2), wa * 0.62))
                    b.set("style", style_str(st))
                    sa = parse_style(a.get("style"))
                    if sa.get("fill", "none") == "none":
                        a.set("data-lucent-drop", "1")
                    else:
                        sa["stroke"] = "none"
                        a.set("style", style_str(sa))


def prune(root):
    for el in list(root.iter()):
        if isinstance(el.tag, str) and el.get("data-lucent-drop") == "1":
            p = el.getparent()
            if p is not None:
                p.remove(el)
    for el in root.iter():
        if isinstance(el.tag, str):
            for k in ("data-lucent-stroke", "data-lucent-width", "data-lucent-drop", "data-lucent-inner"):
                el.attrib.pop(k, None)
    # remove namespaced editor attributes
    for el in root.iter():
        if not isinstance(el.tag, str):
            continue
        for k in list(el.attrib):
            if "sodipodi" in k or "inkscape" in k:
                del el.attrib[k]


def convert_file(src, dst):
    parser = etree.XMLParser(remove_comments=True, remove_blank_text=True, huge_tree=True)
    tree = etree.parse(src, parser)
    root = tree.getroot()
    convert_tree(root)
    etree.cleanup_namespaces(root)
    data = etree.tostring(root, encoding="unicode")
    data = re.sub(r"\s+xmlns:(rdf|cc|dc|sodipodi|inkscape)=\"[^\"]*\"", "", data)
    os.makedirs(os.path.dirname(dst) or ".", exist_ok=True)
    with open(dst, "w", encoding="utf-8") as f:
        f.write(data)


def collect(paths):
    for p in paths:
        if os.path.isdir(p):
            for dirpath, _dirs, files in os.walk(p):
                for f in sorted(files):
                    if f.lower().endswith(".svg"):
                        yield os.path.join(dirpath, f)
        elif p.lower().endswith(".svg"):
            yield p


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    out = argv[1]
    ok = failed = 0
    seen = set()
    for src in collect(argv[2:]):
        name = os.path.basename(src)
        if name in seen:
            continue        # first occurrence wins (same lookup rule as FreeCAD)
        seen.add(name)
        try:
            convert_file(src, os.path.join(out, name))
            ok += 1
        except Exception as exc:  # keep going; report at the end
            failed += 1
            print("FAILED", src, exc, file=sys.stderr)
    print("converted {} icons ({} failed) -> {}".format(ok, failed, out))


if __name__ == "__main__":
    main(sys.argv)
