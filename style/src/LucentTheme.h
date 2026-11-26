// SPDX-License-Identifier: LGPL-2.1-or-later
// Lucent UI — colour tokens.
//
// Values follow the semantic colour roles described in Apple's Human Interface
// Guidelines (label / secondaryLabel / separator / fill / accent ...). They are
// re-implemented here as plain RGBA values; no Apple asset is used.

#pragma once

#include <QColor>
#include <QPalette>

namespace Lucent {

enum class Appearance { Auto, Light, Dark };

struct Theme
{
    bool dark = false;

    // Accent ("tint") colour and the text drawn on top of it.
    QColor accent;
    QColor onAccent;

    // Surfaces
    QColor window;          // window background
    QColor base;            // text fields, lists, trees
    QColor alternateBase;   // alternating rows
    QColor groupFill;       // group boxes / tab panes (subtle inset panel)
    QColor popup;           // menus, tooltips (opaque fallback)

    // Text
    QColor label;
    QColor secondaryLabel;
    QColor tertiaryLabel;

    // Strokes
    QColor separator;
    QColor fieldBorder;
    QColor controlBorder;

    // Fills used for hover / pressed / tracks (Apple "systemFill" family)
    QColor fill;            // strongest
    QColor fill2;
    QColor fill3;
    QColor fill4;           // weakest

    // Glass material (raised controls)
    QColor glassTop;
    QColor glassBottom;
    QColor glassHighlight;  // 1px specular line on the upper edge
    QColor glassShadow;

    QColor focusRing;
    QColor knob;            // slider knob / switch thumb

    static Theme make(bool dark, const QColor& accent);
    QPalette palette() const;
};

// Resolves the appearance that should be used right now.
// Order: env LUCENT_APPEARANCE  >  qApp property "lucent.appearance"
//        > Qt colour scheme (Qt >= 6.5 at run time) > lightness of fallback palette.
bool resolveDark(const QPalette& fallback);

// Resolves the accent colour.
// Order: env LUCENT_ACCENT > qApp property "lucent.accent" > system accent
// (QPalette::Accent, Qt >= 6.6 at run time, opt-in with "system") > Apple systemBlue.
QColor resolveAccent(const QPalette& fallback, bool dark);

// True when the Qt library loaded at run time is at least maj.min.
bool runtimeQtAtLeast(int maj, int min);

} // namespace Lucent
