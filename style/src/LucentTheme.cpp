// SPDX-License-Identifier: LGPL-2.1-or-later
#include "LucentTheme.h"

#include <QApplication>
#include <QGuiApplication>
#include <QStyleHints>
#include <QVariant>
#include <QtGlobal>

namespace Lucent {

namespace {

QColor rgba(int r, int g, int b, qreal a)
{
    QColor c(r, g, b);
    c.setAlphaF(float(a));
    return c;
}

// Composites `over` (may be translucent) on top of the opaque colour `under`.
QColor over(const QColor& under, const QColor& top)
{
    const qreal a = top.alphaF();
    return QColor::fromRgbF(float(under.redF() * (1 - a) + top.redF() * a),
                            float(under.greenF() * (1 - a) + top.greenF() * a),
                            float(under.blueF() * (1 - a) + top.blueF() * a));
}

QString setting(const char* env, const char* prop)
{
    const QByteArray e = qgetenv(env);
    if (!e.isEmpty())
        return QString::fromLocal8Bit(e).trimmed().toLower();
    if (qApp) {
        const QVariant v = qApp->property(prop);
        if (v.isValid())
            return v.toString().trimmed().toLower();
    }
    return {};
}

} // namespace

bool runtimeQtAtLeast(int maj, int min)
{
    const QList<QByteArray> parts = QByteArray(qVersion()).split('.');
    const int rMaj = parts.value(0).toInt();
    const int rMin = parts.value(1).toInt();
    return rMaj > maj || (rMaj == maj && rMin >= min);
}

bool resolveDark(const QPalette& fallback)
{
    const QString s = setting("LUCENT_APPEARANCE", "lucent.appearance");
    if (s == QLatin1String("dark"))
        return true;
    if (s == QLatin1String("light"))
        return false;

    // Qt::ColorScheme (Unknown = 0, Light = 1, Dark = 2) exists from Qt 6.5. We build
    // against older Qt too, so read it through the meta-object system.
    if (runtimeQtAtLeast(6, 5)) {
        const QVariant v = QGuiApplication::styleHints()->property("colorScheme");
        if (v.isValid()) {
            const int scheme = v.toInt();
            if (scheme == 2)
                return true;
            if (scheme == 1)
                return false;
        }
    }
    return fallback.color(QPalette::Window).lightnessF() < 0.45;
}

QColor resolveAccent(const QPalette& fallback, bool dark)
{
    const QString s = setting("LUCENT_ACCENT", "lucent.accent");
    if (s == QLatin1String("system") && runtimeQtAtLeast(6, 6)) {
        // QPalette::Accent == 21 since Qt 6.6 (after PlaceholderText == 20).
        const QColor c = fallback.color(QPalette::Active, QPalette::ColorRole(21));
        if (c.isValid())
            return c;
    }
    if (!s.isEmpty() && s != QLatin1String("system")) {
        const QColor c(s);
        if (c.isValid())
            return c;
    }
    // Apple systemBlue (light / dark variants).
    return dark ? QColor(0x0A, 0x84, 0xFF) : QColor(0x00, 0x7A, 0xFF);
}

Theme Theme::make(bool dark, const QColor& accent)
{
    Theme t;
    t.dark = dark;
    t.accent = accent;
    t.onAccent = accent.lightnessF() > 0.72 ? QColor(0, 0, 0) : QColor(255, 255, 255);

    if (!dark) {
        t.window = QColor(0xF2, 0xF2, 0xF5);
        t.base = QColor(0xFF, 0xFF, 0xFF);
        t.alternateBase = QColor(0xF6, 0xF6, 0xF8);
        t.groupFill = rgba(0, 0, 0, 0.035);
        t.popup = QColor(0xF7, 0xF7, 0xF9);

        t.label = rgba(0, 0, 0, 0.86);
        t.secondaryLabel = rgba(0, 0, 0, 0.55);
        t.tertiaryLabel = rgba(0, 0, 0, 0.30);

        t.separator = rgba(0, 0, 0, 0.10);
        t.fieldBorder = rgba(0, 0, 0, 0.14);
        t.controlBorder = rgba(0, 0, 0, 0.12);

        t.fill = rgba(120, 120, 128, 0.20);
        t.fill2 = rgba(120, 120, 128, 0.16);
        t.fill3 = rgba(118, 118, 128, 0.12);
        t.fill4 = rgba(116, 116, 128, 0.08);

        t.glassTop = rgba(255, 255, 255, 0.98);
        t.glassBottom = rgba(252, 252, 254, 0.90);
        t.glassHighlight = rgba(255, 255, 255, 1.0);
        t.glassShadow = rgba(0, 0, 0, 0.10);
        t.knob = QColor(0xFF, 0xFF, 0xFF);
    }
    else {
        t.window = QColor(0x1E, 0x1E, 0x20);
        t.base = QColor(0x26, 0x26, 0x29);
        t.alternateBase = QColor(0x2B, 0x2B, 0x2E);
        t.groupFill = rgba(255, 255, 255, 0.035);
        t.popup = QColor(0x2C, 0x2C, 0x2F);

        t.label = rgba(255, 255, 255, 0.88);
        t.secondaryLabel = rgba(235, 235, 245, 0.60);
        t.tertiaryLabel = rgba(235, 235, 245, 0.32);

        t.separator = rgba(255, 255, 255, 0.11);
        t.fieldBorder = rgba(255, 255, 255, 0.14);
        t.controlBorder = rgba(255, 255, 255, 0.10);

        t.fill = rgba(120, 120, 128, 0.36);
        t.fill2 = rgba(120, 120, 128, 0.32);
        t.fill3 = rgba(118, 118, 128, 0.24);
        t.fill4 = rgba(116, 116, 128, 0.18);

        t.glassTop = rgba(255, 255, 255, 0.17);
        t.glassBottom = rgba(255, 255, 255, 0.11);
        t.glassHighlight = rgba(255, 255, 255, 0.24);
        t.glassShadow = rgba(0, 0, 0, 0.45);
        t.knob = QColor(0xEC, 0xEC, 0xEE);
    }

    t.focusRing = accent;
    t.focusRing.setAlphaF(dark ? 0.60f : 0.45f);
    return t;
}

QPalette Theme::palette() const
{
    QPalette p;
    const QColor text = over(base, label);
    const QColor windowText = over(window, label);
    const QColor button = dark ? QColor(0x3A, 0x3A, 0x3D) : QColor(0xFF, 0xFF, 0xFF);
    const QColor disabledText = over(window, tertiaryLabel);

    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(group, QPalette::Window, window);
        p.setColor(group, QPalette::WindowText, windowText);
        p.setColor(group, QPalette::Base, base);
        p.setColor(group, QPalette::AlternateBase, alternateBase);
        p.setColor(group, QPalette::ToolTipBase, popup);
        p.setColor(group, QPalette::ToolTipText, over(popup, label));
        p.setColor(group, QPalette::PlaceholderText, over(base, tertiaryLabel));
        p.setColor(group, QPalette::Text, text);
        p.setColor(group, QPalette::Button, button);
        p.setColor(group, QPalette::ButtonText, over(button, label));
        p.setColor(group, QPalette::BrightText, dark ? QColor(0xFF, 0x45, 0x3A) : QColor(0xFF, 0x3B, 0x30));
        p.setColor(group, QPalette::Light, dark ? over(window, rgba(255, 255, 255, 0.16)) : QColor(255, 255, 255));
        p.setColor(group, QPalette::Midlight, over(window, rgba(dark ? 255 : 0, dark ? 255 : 0, dark ? 255 : 0, 0.06)));
        p.setColor(group, QPalette::Mid, over(window, separator));
        p.setColor(group, QPalette::Dark, over(window, rgba(dark ? 255 : 0, dark ? 255 : 0, dark ? 255 : 0, 0.22)));
        p.setColor(group, QPalette::Shadow, rgba(0, 0, 0, dark ? 0.6 : 0.25));
        p.setColor(group, QPalette::Highlight, accent);
        p.setColor(group, QPalette::HighlightedText, onAccent);
        p.setColor(group, QPalette::Link, accent);
        p.setColor(group, QPalette::LinkVisited, accent.darker(125));
    }

    // Unfocused selection: lighter tint so the selection stays visible (important in CAD,
    // where focus is usually in the 3D view) while reading as "inactive".
    const QColor inactiveSel = over(base, QColor(accent.red(), accent.green(), accent.blue(), dark ? 110 : 70));
    p.setColor(QPalette::Inactive, QPalette::Highlight, inactiveSel);
    p.setColor(QPalette::Inactive, QPalette::HighlightedText, text);

    p.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
    p.setColor(QPalette::Disabled, QPalette::Text, over(base, tertiaryLabel));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, over(button, tertiaryLabel));
    p.setColor(QPalette::Disabled, QPalette::Highlight, over(base, fill));
    p.setColor(QPalette::Disabled, QPalette::HighlightedText, disabledText);

    if (runtimeQtAtLeast(6, 6)) {
        // QPalette::Accent (role 21). Only touch it when the running Qt knows the role.
        for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
            p.setColor(group, QPalette::ColorRole(21), accent);
    }
    return p;
}

} // namespace Lucent
