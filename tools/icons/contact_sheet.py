#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Render SVG icons into a labelled grid PNG (needs PySide6).

    python contact_sheet.py out.png icon1.svg icon2.svg ... [--size 32] [--cols 12] [--bg #f2f2f5]
"""
import argparse
import os
import sys

from PySide6 import QtCore, QtGui, QtSvg


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("svgs", nargs="+")
    ap.add_argument("--size", type=int, default=32)
    ap.add_argument("--cols", type=int, default=12)
    ap.add_argument("--bg", default="#f2f2f5")
    ap.add_argument("--fg", default="#333333")
    ap.add_argument("--scale", type=float, default=2.0)
    args = ap.parse_args()

    app = QtGui.QGuiApplication(sys.argv[:1])
    s = args.size
    cell_w, cell_h = max(s + 24, 96), s + 30
    rows = (len(args.svgs) + args.cols - 1) // args.cols
    img = QtGui.QImage(int(cell_w * args.cols * args.scale), int(cell_h * rows * args.scale),
                       QtGui.QImage.Format_ARGB32_Premultiplied)
    img.fill(QtGui.QColor(args.bg))
    p = QtGui.QPainter(img)
    p.scale(args.scale, args.scale)
    p.setRenderHint(QtGui.QPainter.Antialiasing)
    font = QtGui.QFont()
    font.setPixelSize(8)
    p.setFont(font)
    for i, path in enumerate(args.svgs):
        r, c = divmod(i, args.cols)
        x, y = c * cell_w, r * cell_h
        rend = QtSvg.QSvgRenderer(path)
        rend.render(p, QtCore.QRectF(x + (cell_w - s) / 2, y + 4, s, s))
        p.setPen(QtGui.QColor(args.fg))
        name = os.path.splitext(os.path.basename(path))[0]
        p.drawText(QtCore.QRectF(x + 2, y + s + 6, cell_w - 4, 20),
                   QtCore.Qt.AlignHCenter | QtCore.Qt.TextWrapAnywhere, name[:40])
    p.end()
    img.save(args.out)
    print("wrote", args.out, len(args.svgs), "icons")


if __name__ == "__main__":
    main()
