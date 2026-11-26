// SPDX-License-Identifier: LGPL-2.1-or-later
#include "LucentStyle.h"
#include "LucentAnimator.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QEvent>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollBar>
#include <QSlider>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QTableView>
#include <QToolButton>
#include <QtMath>

namespace Lucent {

// ---------------------------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------------------------
namespace {

QColor alpha(QColor c, qreal factor)
{
    c.setAlphaF(float(qBound<qreal>(0.0, c.alphaF() * factor, 1.0)));
    return c;
}

QColor over(const QColor& under, const QColor& top)
{
    const qreal a = top.alphaF();
    return QColor::fromRgbF(float(under.redF() * (1 - a) + top.redF() * a),
                            float(under.greenF() * (1 - a) + top.greenF() * a),
                            float(under.blueF() * (1 - a) + top.blueF() * a));
}

QColor mix(const QColor& a, const QColor& b, qreal t)
{
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t),
                            float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t),
                            float(a.alphaF() + (b.alphaF() - a.alphaF()) * t));
}

QPainterPath rounded(const QRectF& r, qreal radius)
{
    QPainterPath path;
    const qreal rad = qMin(radius, qMin(r.width(), r.height()) / 2.0);
    path.addRoundedRect(r, rad, rad);
    return path;
}

qreal controlRadius(qreal height)
{
    // Capsule for regular controls, but never wider than 9px so tall buttons stay rounded
    // rectangles (the Liquid-Glass era of Apple's HIG favours concentric, soft shapes).
    return qMin(height / 2.0, 9.0);
}

QRegion roundedRegion(const QRect& r, qreal radius)
{
    return QRegion(rounded(QRectF(r), radius).toFillPolygon().toPolygon());
}

bool isEnabled(const QStyleOption* o) { return o->state & QStyle::State_Enabled; }
bool isHovered(const QStyleOption* o) { return (o->state & QStyle::State_MouseOver) && isEnabled(o); }
bool isSunken(const QStyleOption* o) { return o->state & QStyle::State_Sunken; }
bool isOn(const QStyleOption* o) { return o->state & QStyle::State_On; }
bool keyboardFocus(const QStyleOption* o)
{
    return (o->state & QStyle::State_HasFocus) && (o->state & QStyle::State_KeyboardFocusChange);
}

constexpr qreal kFieldRadius = 6.0;
constexpr qreal kPanelRadius = 10.0;
constexpr qreal kMenuRadius = 10.0;

// Qt deletes the previous application style when a new one is set, so in practice
// there is one live instance; the most recently created one is the active one.
LucentStyle* s_current = nullptr;

} // namespace

// ---------------------------------------------------------------------------------------------
// construction / theme
// ---------------------------------------------------------------------------------------------
LucentStyle::LucentStyle()
    : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion")))
{
    setObjectName(QStringLiteral("Lucent"));
    m_animator = new Animator(this);
    s_current = this;
    const bool dark = resolveDark(systemPalette());
    m_theme = Theme::make(dark, resolveAccent(systemPalette(), dark));

    // Live settings. Installed for the whole lifetime of the style (not in polish/unpolish):
    // when a stylesheet is active Qt wraps this style in QStyleSheetStyle, which may
    // unpolish the application without polishing the base style again. A destroyed
    // filter object is removed from qApp automatically.
    if (qApp) {
        qApp->installEventFilter(this);
        if (runtimeQtAtLeast(6, 5)) {
            // String based connection: the signal does not exist in the Qt we may build against.
            QObject::connect(QGuiApplication::styleHints(), SIGNAL(colorSchemeChanged(Qt::ColorScheme)),
                             this, SLOT(refreshTheme()), Qt::UniqueConnection);
        }
    }
}

LucentStyle::~LucentStyle()
{
    if (s_current == this)
        s_current = nullptr;
}

bool LucentStyle::isApplicationStyle() const { return s_current == this; }

QPalette LucentStyle::systemPalette()
{
    // The palette the application had before any Lucent instance replaced it. Used as
    // the last-resort light/dark hint and as the source of the OS accent colour.
    static QPalette pal;
    static bool captured = false;
    if (!captured && qApp) {
        pal = QGuiApplication::palette();
        captured = true;
    }
    return pal;
}

void LucentStyle::refreshTheme()
{
    if (!isApplicationStyle() || !qApp)
        return;
    const bool dark = resolveDark(systemPalette());
    const QColor accent = resolveAccent(systemPalette(), dark);
    if (dark == m_theme.dark && accent == m_theme.accent)
        return;
    // Re-install a fresh style instead of patching palettes in place: Qt (and
    // QStyleSheetStyle, which the host application may wrap around us) cache palettes
    // and polish state per widget; a full style switch is the only reliable refresh.
    // Deferred, because setStyle() deletes this object.
    QTimer::singleShot(0, qApp, []() { QApplication::setStyle(new LucentStyle()); });
}

bool LucentStyle::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == qApp && event->type() == QEvent::DynamicPropertyChange && isApplicationStyle()) {
        const auto* e = static_cast<QDynamicPropertyChangeEvent*>(event);
        if (e->propertyName().startsWith("lucent."))
            QMetaObject::invokeMethod(this, "refreshTheme", Qt::QueuedConnection);
    }
    return QProxyStyle::eventFilter(obj, event);
}

QPalette LucentStyle::standardPalette() const { return m_theme.palette(); }

void LucentStyle::polish(QPalette& pal) { pal = m_theme.palette(); }

void LucentStyle::polish(QApplication* app)
{
    QProxyStyle::polish(app);
    if (!app)
        return;
    // Re-resolve now: the application may have set "lucent.*" properties before
    // creating the style.
    const bool dark = resolveDark(systemPalette());
    m_theme = Theme::make(dark, resolveAccent(systemPalette(), dark));
    // Applications (FreeCAD included) may have set an explicit palette, which would
    // otherwise mask the style palette. Force ours.
    app->setPalette(m_theme.palette());
}

void LucentStyle::unpolish(QApplication* app)
{
    QProxyStyle::unpolish(app);
}

bool LucentStyle::translucentPopups() const
{
    const QByteArray env = qgetenv("LUCENT_TRANSLUCENT_POPUPS");
    if (!env.isEmpty())
        return env != "0";
    const QString platform = QGuiApplication::platformName();
    // macOS and Wayland compositors handle per-pixel alpha on popups reliably.
    // Windows gets native rounded popups from DWM in a later phase; X11 may lack a
    // compositor. Both fall back to a (non-antialiased) window mask.
    return platform == QLatin1String("cocoa") || platform.startsWith(QLatin1String("wayland"));
}

void LucentStyle::applyHostProperties(QWidget* w) const
{
    const QMetaObject* mo = w->metaObject();
    if (mo->indexOfProperty("groupBackground") >= 0)
        w->setProperty("groupBackground", QBrush(over(m_theme.base, m_theme.fill4)));
    if (mo->indexOfProperty("groupTextColor") >= 0)
        w->setProperty("groupTextColor", over(m_theme.base, m_theme.secondaryLabel));
}

void LucentStyle::polish(QWidget* w)
{
    QProxyStyle::polish(w);
    if (!w)
        return;

    if (qobject_cast<QAbstractButton*>(w) || qobject_cast<QComboBox*>(w)
        || qobject_cast<QAbstractSpinBox*>(w) || qobject_cast<QScrollBar*>(w)
        || qobject_cast<QSlider*>(w) || qobject_cast<QTabBar*>(w) || qobject_cast<QGroupBox*>(w)
        || qobject_cast<QHeaderView*>(w)) {
        w->setAttribute(Qt::WA_Hover, true);
    }
    if (auto* view = qobject_cast<QAbstractItemView*>(w))
        view->viewport()->setAttribute(Qt::WA_Hover, true);

    if (qobject_cast<QScrollBar*>(w))
        w->setAttribute(Qt::WA_OpaquePaintEvent, false);

    if (auto* bar = qobject_cast<QTabBar*>(w))
        bar->setDrawBase(false);

    // Widgets of the host application that expose colours as Qt properties (normally
    // set from a stylesheet with "qproperty-..."). FreeCAD's property editor uses
    // groupBackground / groupTextColor for its category rows.
    applyHostProperties(w);

    const bool isTip = w->inherits("QTipLabel");
    if ((qobject_cast<QMenu*>(w) || isTip) && translucentPopups()) {
        w->setAttribute(Qt::WA_TranslucentBackground, true);
        w->setProperty("_lucent_translucent", true);
    }
}

void LucentStyle::unpolish(QWidget* w)
{
    if (w && w->property("_lucent_translucent").toBool()) {
        w->setAttribute(Qt::WA_TranslucentBackground, false);
        w->setProperty("_lucent_translucent", QVariant());
    }
    QProxyStyle::unpolish(w);
}

qreal LucentStyle::anim(const QWidget* w, int channel, bool on, int ms) const
{
    return m_animator->level(w, channel, on ? 1.0 : 0.0, ms);
}

// ---------------------------------------------------------------------------------------------
// material painters
// ---------------------------------------------------------------------------------------------
void LucentStyle::paintGlass(QPainter* p, const QRectF& r, qreal radius, qreal hover, qreal press,
                             bool enabled) const
{
    const Theme& t = m_theme;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    if (!enabled)
        p->setOpacity(p->opacity() * 0.55);

    // Soft drop shadow (two stacked translucent layers approximate a blur).
    if (enabled) {
        p->setPen(Qt::NoPen);
        p->setBrush(alpha(t.glassShadow, 0.55));
        p->drawPath(rounded(r.translated(0, 0.6), radius));
        p->setBrush(alpha(t.glassShadow, 0.25));
        p->drawPath(rounded(r.adjusted(-0.4, 0.4, 0.4, 1.4), radius + 0.4));
    }

    // Body: vertical gradient = the "material".
    QLinearGradient body(r.topLeft(), r.bottomLeft());
    body.setColorAt(0.0, t.glassTop);
    body.setColorAt(1.0, t.glassBottom);
    const QPainterPath shape = rounded(r, radius);
    p->setPen(Qt::NoPen);
    p->setBrush(body);
    p->drawPath(shape);

    // Interaction overlay.
    const qreal ov = hover * (t.dark ? 0.07 : 0.03) + press * (t.dark ? 0.12 : 0.08);
    if (ov > 0.001) {
        p->setBrush(t.dark ? QColor::fromRgbF(1, 1, 1, float(ov)) : QColor::fromRgbF(0, 0, 0, float(ov)));
        p->drawPath(shape);
    }

    // Hairline border.
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(t.controlBorder, 1.0));
    p->drawPath(rounded(r.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5));

    // Specular rim: bright on the top edge, fading out by mid height.
    QLinearGradient rim(r.topLeft(), r.bottomLeft());
    rim.setColorAt(0.0, alpha(t.glassHighlight, 1.0 - press * 0.6));
    rim.setColorAt(0.45, alpha(t.glassHighlight, 0.0));
    rim.setColorAt(1.0, alpha(t.glassHighlight, 0.0));
    p->setPen(QPen(QBrush(rim), 1.0));
    p->drawPath(rounded(r.adjusted(1.0, 1.0, -1.0, -1.0), radius - 1.0));
    p->restore();
}

void LucentStyle::paintAccent(QPainter* p, const QRectF& r, qreal radius, qreal hover, qreal press,
                              bool enabled) const
{
    const Theme& t = m_theme;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    QColor base = t.accent;
    if (!enabled)
        base = over(t.window, t.fill);
    base = mix(base, base.lighter(112), hover);
    base = mix(base, base.darker(115), press);

    if (enabled) {
        p->setPen(Qt::NoPen);
        p->setBrush(alpha(t.accent.darker(150), 0.25));
        p->drawPath(rounded(r.translated(0, 0.8), radius));
    }
    QLinearGradient body(r.topLeft(), r.bottomLeft());
    body.setColorAt(0.0, base.lighter(108));
    body.setColorAt(1.0, base);
    const QPainterPath shape = rounded(r, radius);
    p->setPen(Qt::NoPen);
    p->setBrush(body);
    p->drawPath(shape);

    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(alpha(base.darker(125), 0.55), 1.0));
    p->drawPath(rounded(r.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5));

    QLinearGradient rim(r.topLeft(), r.bottomLeft());
    rim.setColorAt(0.0, QColor::fromRgbF(1, 1, 1, enabled ? 0.38f : 0.15f));
    rim.setColorAt(0.5, QColor::fromRgbF(1, 1, 1, 0.0f));
    p->setPen(QPen(QBrush(rim), 1.0));
    p->drawPath(rounded(r.adjusted(1.0, 1.0, -1.0, -1.0), radius - 1.0));
    p->restore();
}

void LucentStyle::paintField(QPainter* p, const QRectF& r, qreal radius, bool enabled, qreal focus,
                             const QColor& fill) const
{
    const Theme& t = m_theme;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    const QPainterPath shape = rounded(r, radius);
    p->setPen(Qt::NoPen);
    p->setBrush(enabled ? fill : over(fill, t.fill4));
    p->drawPath(shape);

    // Inner top shade (a field is "pressed into" the surface).
    QLinearGradient inner(r.topLeft(), r.bottomLeft());
    inner.setColorAt(0.0, QColor::fromRgbF(0, 0, 0, t.dark ? 0.18f : 0.05f));
    inner.setColorAt(0.25, QColor::fromRgbF(0, 0, 0, 0.0f));
    p->setBrush(inner);
    p->drawPath(shape);

    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(mix(t.fieldBorder, t.accent, focus), 1.0));
    p->drawPath(rounded(r.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5));
    p->restore();
    if (focus > 0.001)
        paintFocusRing(p, r, radius, focus);
}

void LucentStyle::paintFocusRing(QPainter* p, const QRectF& r, qreal radius, qreal level) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(alpha(m_theme.focusRing, level), 3.0));
    p->drawPath(rounded(r.adjusted(-0.5, -0.5, 0.5, 0.5), radius + 0.5));
    p->restore();
}

void LucentStyle::paintChevron(QPainter* p, const QRectF& r, Qt::ArrowType dir, const QColor& c,
                               qreal width) const
{
    const qreal s = qBound<qreal>(5.0, qMin(r.width(), r.height()) * 0.55, 10.0);
    const QPointF ctr = r.center();
    const qreal a = s / 2.0;          // half length along the base
    const qreal b = s * 0.28;         // half depth
    QPainterPath path;
    switch (dir) {
        case Qt::UpArrow:
            path.moveTo(ctr.x() - a, ctr.y() + b);
            path.lineTo(ctr.x(), ctr.y() - b);
            path.lineTo(ctr.x() + a, ctr.y() + b);
            break;
        case Qt::LeftArrow:
            path.moveTo(ctr.x() + b, ctr.y() - a);
            path.lineTo(ctr.x() - b, ctr.y());
            path.lineTo(ctr.x() + b, ctr.y() + a);
            break;
        case Qt::RightArrow:
            path.moveTo(ctr.x() - b, ctr.y() - a);
            path.lineTo(ctr.x() + b, ctr.y());
            path.lineTo(ctr.x() - b, ctr.y() + a);
            break;
        default:
            path.moveTo(ctr.x() - a, ctr.y() - b);
            path.lineTo(ctr.x(), ctr.y() + b);
            path.lineTo(ctr.x() + a, ctr.y() - b);
            break;
    }
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(path);
    p->restore();
}

void LucentStyle::paintCheckMark(QPainter* p, const QRectF& r, const QColor& c, qreal width) const
{
    QPainterPath path;
    path.moveTo(r.left() + r.width() * 0.24, r.top() + r.height() * 0.53);
    path.lineTo(r.left() + r.width() * 0.42, r.top() + r.height() * 0.71);
    path.lineTo(r.left() + r.width() * 0.77, r.top() + r.height() * 0.31);
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(path);
    p->restore();
}

// ---------------------------------------------------------------------------------------------
// primitives
// ---------------------------------------------------------------------------------------------
void LucentStyle::drawPrimitive(PrimitiveElement pe, const QStyleOption* opt, QPainter* p,
                                const QWidget* w) const
{
    const Theme& t = m_theme;
    switch (pe) {
        case PE_PanelButtonCommand:
        case PE_PanelButtonBevel: {
            const auto* bopt = qstyleoption_cast<const QStyleOptionButton*>(opt);
            const bool enabled = isEnabled(opt);
            const QRectF r = QRectF(opt->rect).adjusted(1.5, 1.0, -1.5, -2.0);
            const qreal radius = controlRadius(r.height());
            const qreal hover = anim(w, Hover, isHovered(opt));
            const qreal press = anim(w, Press, isSunken(opt), 70);

            if (bopt && (bopt->features & QStyleOptionButton::Flat)) {
                const qreal lvl = hover * 0.6 + press;
                if (lvl > 0.001 || isOn(opt)) {
                    p->save();
                    p->setRenderHint(QPainter::Antialiasing, true);
                    p->setPen(Qt::NoPen);
                    p->setBrush(alpha(t.fill2, qMin<qreal>(1.0, lvl + (isOn(opt) ? 0.8 : 0.0))));
                    p->drawPath(rounded(r, radius));
                    p->restore();
                }
            }
            else if ((bopt && (bopt->features & QStyleOptionButton::DefaultButton) && enabled)
                     || (isOn(opt) && enabled)) {
                paintAccent(p, r, radius, hover, press, enabled);
            }
            else {
                paintGlass(p, r, radius, hover, press, enabled);
            }
            if (keyboardFocus(opt))
                paintFocusRing(p, r, radius, 1.0);
            return;
        }

        case PE_FrameDefaultButton:
        case PE_FrameButtonTool:
        case PE_FrameFocusRect:
        case PE_FrameTabBarBase:
        case PE_FrameStatusBarItem:
        case PE_IndicatorDockWidgetResizeHandle:
        case PE_PanelMenuBar:
        case PE_PanelToolBar:
        case PE_FrameMenu:
        case PE_PanelScrollAreaCorner:
            return;

        case PE_PanelButtonTool:
        case PE_IndicatorButtonDropDown: {
            const bool enabled = isEnabled(opt);
            const QRectF r = QRectF(opt->rect).adjusted(1, 1, -1, -1);
            if (!(opt->state & State_AutoRaise)) {
                // Stand-alone tool buttons ("...", colour pickers) look like push buttons.
                const qreal radius = controlRadius(r.height());
                paintGlass(p, r.adjusted(0.5, 0, -0.5, -1), radius, anim(w, Hover, isHovered(opt)),
                           anim(w, Press, isSunken(opt), 70), enabled);
                return;
            }
            const qreal hover = anim(w, Hover, isHovered(opt) || (opt->state & State_Raised));
            const qreal press = anim(w, Press, isSunken(opt), 70);
            const qreal radius = qMin<qreal>(7.0, r.height() / 2.0);
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(Qt::NoPen);
            if (isOn(opt) && enabled) {
                p->setBrush(alpha(t.accent, t.dark ? 0.32 : 0.17));
                p->drawPath(rounded(r, radius));
            }
            const qreal lvl = hover * 0.55 + press * 0.9;
            if (lvl > 0.001) {
                p->setBrush(alpha(t.fill2, lvl));
                p->drawPath(rounded(r, radius));
            }
            p->restore();
            return;
        }

        case PE_PanelLineEdit: {
            const auto* fopt = qstyleoption_cast<const QStyleOptionFrame*>(opt);
            if (fopt && fopt->lineWidth > 0) {
                const QRectF r = QRectF(opt->rect).adjusted(1, 1, -1, -1);
                const qreal focus = anim(w, Focus, opt->state & State_HasFocus, 160);
                paintField(p, r, kFieldRadius, isEnabled(opt), focus, opt->palette.color(QPalette::Base));
                return;
            }
            break;
        }

        case PE_FrameLineEdit: {
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(t.fieldBorder, 1.0));
            p->drawPath(rounded(QRectF(opt->rect).adjusted(1.5, 1.5, -1.5, -1.5), kFieldRadius));
            p->restore();
            return;
        }

        case PE_IndicatorCheckBox:
        case PE_IndicatorItemViewItemCheck:
        case PE_IndicatorRadioButton: {
            const bool radio = pe == PE_IndicatorRadioButton;
            const bool enabled = isEnabled(opt);
            const qreal side = qMin(opt->rect.width(), opt->rect.height());
            QRectF r(0, 0, side - 1, side - 1);
            r.moveCenter(QRectF(opt->rect).center());
            const qreal radius = radio ? r.width() / 2.0 : 4.0;
            const bool view = pe == PE_IndicatorItemViewItemCheck;
            const qreal hover = view ? 0.0 : anim(w, Hover, isHovered(opt));
            const qreal press = view ? 0.0 : anim(w, Press, isSunken(opt), 70);
            const bool on = isOn(opt);
            const bool partial = opt->state & State_NoChange;
            if (on || partial) {
                paintAccent(p, r, radius, hover, press, enabled);
                const QColor mark = enabled ? t.onAccent : over(t.window, t.tertiaryLabel);
                p->save();
                p->setRenderHint(QPainter::Antialiasing, true);
                if (radio) {
                    QRectF dot(0, 0, r.width() * 0.38, r.height() * 0.38);
                    dot.moveCenter(r.center());
                    p->setPen(Qt::NoPen);
                    p->setBrush(mark);
                    p->drawEllipse(dot);
                }
                else if (partial) {
                    p->setPen(QPen(mark, 1.8, Qt::SolidLine, Qt::RoundCap));
                    p->drawLine(QPointF(r.left() + r.width() * 0.28, r.center().y()),
                                QPointF(r.right() - r.width() * 0.28, r.center().y()));
                }
                else {
                    paintCheckMark(p, r, mark, 1.8);
                }
                p->restore();
            }
            else {
                p->save();
                p->setRenderHint(QPainter::Antialiasing, true);
                // Unchecked: a small sunken field with a crisp border.
                p->setPen(Qt::NoPen);
                p->setBrush(t.dark ? alpha(QColor(255, 255, 255), 0.08 + hover * 0.05)
                                   : QColor(255, 255, 255));
                p->drawPath(rounded(r, radius));
                p->setBrush(Qt::NoBrush);
                const QColor border = t.dark ? alpha(QColor(255, 255, 255), 0.24) : alpha(QColor(0, 0, 0), 0.26);
                p->setPen(QPen(mix(border, alpha(t.label, 0.5), hover * 0.6), 1.0));
                if (!enabled)
                    p->setOpacity(0.5);
                p->drawPath(rounded(r.adjusted(0.5, 0.5, -0.5, -0.5), radius - 0.5));
                p->restore();
            }
            if (keyboardFocus(opt))
                paintFocusRing(p, r, radius, 1.0);
            return;
        }

        case PE_IndicatorMenuCheckMark: {
            const QColor c = opt->palette.color(QPalette::ButtonText);
            QRectF r(0, 0, 12, 12);
            r.moveCenter(QRectF(opt->rect).center());
            paintCheckMark(p, r, c, 1.7);
            return;
        }

        case PE_IndicatorArrowUp:
        case PE_IndicatorArrowDown:
        case PE_IndicatorArrowLeft:
        case PE_IndicatorArrowRight: {
            Qt::ArrowType dir = Qt::DownArrow;
            if (pe == PE_IndicatorArrowUp)
                dir = Qt::UpArrow;
            else if (pe == PE_IndicatorArrowLeft)
                dir = Qt::LeftArrow;
            else if (pe == PE_IndicatorArrowRight)
                dir = Qt::RightArrow;
            QColor c = opt->palette.color(QPalette::ButtonText);
            if (!isEnabled(opt))
                c = alpha(c, 0.4);
            else
                c = alpha(c, 0.75);
            paintChevron(p, QRectF(opt->rect), dir, c, 1.5);
            return;
        }

        case PE_IndicatorBranch: {
            if (!(opt->state & State_Children))
                return;
            QRectF r(0, 0, 10, 10);
            r.moveCenter(QRectF(opt->rect).center());
            const bool open = opt->state & State_Open;
            const bool rtl = opt->direction == Qt::RightToLeft;
            const QColor c = over(opt->palette.color(QPalette::Base), t.secondaryLabel);
            paintChevron(p, r, open ? Qt::DownArrow : (rtl ? Qt::LeftArrow : Qt::RightArrow), c, 1.5);
            return;
        }

        case PE_IndicatorHeaderArrow: {
            if (const auto* h = qstyleoption_cast<const QStyleOptionHeader*>(opt)) {
                QRectF r(0, 0, 9, 9);
                r.moveCenter(QRectF(opt->rect).center());
                const QColor c = over(opt->palette.color(QPalette::Base), t.secondaryLabel);
                paintChevron(p, r, h->sortIndicator == QStyleOptionHeader::SortUp ? Qt::UpArrow : Qt::DownArrow,
                             c, 1.4);
            }
            return;
        }

        case PE_PanelItemViewItem: {
            const auto* vopt = qstyleoption_cast<const QStyleOptionViewItem*>(opt);
            if (!vopt)
                break;
            if (vopt->backgroundBrush.style() != Qt::NoBrush)
                p->fillRect(opt->rect, vopt->backgroundBrush);
            const bool selected = opt->state & State_Selected;
            const bool hover = (opt->state & State_MouseOver) && isEnabled(opt);
            if (!selected && !hover)
                return;

            QRectF r = opt->rect;
            const bool table = qobject_cast<const QTableView*>(w) != nullptr;
            if (table) {
                p->fillRect(r, selected ? opt->palette.brush(opt->state & State_Active ? QPalette::Active
                                                                                       : QPalette::Inactive,
                                                             QPalette::Highlight)
                                        : QBrush(t.fill4));
                return;
            }
            const auto pos = vopt->viewItemPosition;
            const bool roundLeft = pos == QStyleOptionViewItem::Beginning
                || pos == QStyleOptionViewItem::OnlyOne || pos == QStyleOptionViewItem::Invalid;
            const bool roundRight = pos == QStyleOptionViewItem::End
                || pos == QStyleOptionViewItem::OnlyOne || pos == QStyleOptionViewItem::Invalid;
            const qreal radius = 5.0;
            // Draw a rounded shape that extends past the non-rounded sides and clip.
            QRectF shape = r;
            if (!roundLeft)
                shape.setLeft(shape.left() - 2 * radius);
            if (!roundRight)
                shape.setRight(shape.right() + 2 * radius);
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setClipRect(r);
            p->setPen(Qt::NoPen);
            if (selected) {
                const QPalette::ColorGroup g = !isEnabled(opt) ? QPalette::Disabled
                    : (opt->state & State_Active)              ? QPalette::Active
                                                               : QPalette::Inactive;
                p->setBrush(opt->palette.color(g, QPalette::Highlight));
            }
            else {
                p->setBrush(t.fill4);
            }
            p->drawPath(rounded(shape.adjusted(0, 0.5, 0, -0.5), radius));
            p->restore();
            return;
        }

        case PE_FrameGroupBox:
        case PE_FrameTabWidget: {
            // FreeCAD's overlay panels float over the 3D view and must stay frameless.
            if (w && w->inherits("Gui::OverlayTabWidget"))
                return;
            const QRectF r = QRectF(opt->rect).adjusted(0.5, 0.5, -0.5, -0.5);
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(QPen(t.separator, 1.0));
            p->setBrush(t.groupFill);
            p->drawPath(rounded(r, kPanelRadius));
            p->restore();
            return;
        }

        case PE_Frame:
        case PE_FrameWindow:
        case PE_FrameDockWidget: {
            p->save();
            p->setPen(QPen(over(t.window, t.separator), 1.0));
            p->setBrush(Qt::NoBrush);
            p->drawRect(QRectF(opt->rect).adjusted(0.5, 0.5, -0.5, -0.5));
            p->restore();
            return;
        }

        case PE_PanelMenu:
        case PE_PanelTipLabel: {
            const bool translucent = w && w->testAttribute(Qt::WA_TranslucentBackground);
            const qreal radius = pe == PE_PanelMenu ? kMenuRadius : 7.0;
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            if (translucent) {
                p->setCompositionMode(QPainter::CompositionMode_Source);
                p->fillRect(opt->rect, Qt::transparent);
                p->setCompositionMode(QPainter::CompositionMode_SourceOver);
            }
            const QRectF r = QRectF(opt->rect).adjusted(0.5, 0.5, -0.5, -0.5);
            QColor fill = t.popup;
            if (translucent)
                fill.setAlphaF(0.94f);
            p->setPen(Qt::NoPen);
            p->setBrush(fill);
            p->drawPath(rounded(r, radius));
            // Faint specular rim at the top edge, like the menus' glass material.
            QLinearGradient rim(r.topLeft(), r.bottomLeft());
            rim.setColorAt(0.0, alpha(t.glassHighlight, t.dark ? 0.8 : 0.9));
            rim.setColorAt(0.08, alpha(t.glassHighlight, 0.0));
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(QBrush(rim), 1.0));
            p->drawPath(rounded(r.adjusted(1, 1, -1, -1), radius - 1));
            p->setPen(QPen(t.dark ? alpha(QColor(255, 255, 255), 0.16) : alpha(QColor(0, 0, 0), 0.14), 1.0));
            p->drawPath(rounded(r, radius));
            p->restore();
            return;
        }

        case PE_IndicatorToolBarHandle: {
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(Qt::NoPen);
            p->setBrush(t.fill);
            const QRectF r = opt->rect;
            QRectF grip;
            if (opt->state & State_Horizontal)
                grip = QRectF(0, 0, 3, qMin<qreal>(16, r.height() - 8));
            else
                grip = QRectF(0, 0, qMin<qreal>(16, r.width() - 8), 3);
            grip.moveCenter(r.center());
            p->drawPath(rounded(grip, 1.5));
            p->restore();
            return;
        }

        case PE_IndicatorToolBarSeparator: {
            p->save();
            const QRectF r = opt->rect;
            p->setPen(QPen(over(t.window, t.separator), 1.0));
            if (opt->state & State_Horizontal) {
                const qreal x = qRound(r.center().x()) + 0.5;
                p->drawLine(QPointF(x, r.top() + r.height() * 0.2), QPointF(x, r.bottom() - r.height() * 0.2));
            }
            else {
                const qreal y = qRound(r.center().y()) + 0.5;
                p->drawLine(QPointF(r.left() + r.width() * 0.2, y), QPointF(r.right() - r.width() * 0.2, y));
            }
            p->restore();
            return;
        }

        case PE_IndicatorTabClose: {
            const bool hovered = (opt->state & (State_MouseOver | State_Raised)) && isEnabled(opt);
            const bool pressed = isSunken(opt);
            QRectF r(0, 0, 16, 16);
            r.moveCenter(QRectF(opt->rect).center());
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            if (hovered || pressed) {
                p->setPen(Qt::NoPen);
                p->setBrush(pressed ? t.fill : t.fill3);
                p->drawEllipse(r);
            }
            const QColor c = over(t.window, t.secondaryLabel);
            p->setPen(QPen(c, 1.4, Qt::SolidLine, Qt::RoundCap));
            const qreal k = 3.6;
            const QPointF ctr = r.center();
            p->drawLine(ctr + QPointF(-k, -k), ctr + QPointF(k, k));
            p->drawLine(ctr + QPointF(-k, k), ctr + QPointF(k, -k));
            p->restore();
            return;
        }

        default:
            break;
    }
    QProxyStyle::drawPrimitive(pe, opt, p, w);
}

// ---------------------------------------------------------------------------------------------
// controls
// ---------------------------------------------------------------------------------------------
void LucentStyle::paintTab(const QStyleOptionTab* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    const bool vertical = opt->shape == QTabBar::RoundedWest || opt->shape == QTabBar::RoundedEast
        || opt->shape == QTabBar::TriangularWest || opt->shape == QTabBar::TriangularEast;
    const bool selected = opt->state & State_Selected;
    const bool hovered = isHovered(opt) && !selected;
    const bool document = opt->documentMode;

    QRectF r = opt->rect;
    r = vertical ? r.adjusted(2, 0, -2, 0) : r.adjusted(0, 2, 0, -2);
    const qreal thick = vertical ? r.width() : r.height();
    const qreal radius = qMin<qreal>(thick / 2.0, 9.0);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);

    if (!document) {
        // Segmented-control track: only the outer ends of the group are rounded.
        const auto pos = opt->position;
        const bool first = pos == QStyleOptionTab::Beginning || pos == QStyleOptionTab::OnlyOneTab;
        const bool last = pos == QStyleOptionTab::End || pos == QStyleOptionTab::OnlyOneTab;
        QRectF shape = r;
        if (vertical) {
            if (!first)
                shape.setTop(shape.top() - 2 * radius);
            if (!last)
                shape.setBottom(shape.bottom() + 2 * radius);
        }
        else {
            if (!first)
                shape.setLeft(shape.left() - 2 * radius);
            if (!last)
                shape.setRight(shape.right() + 2 * radius);
        }
        p->save();
        p->setClipRect(QRectF(opt->rect));
        p->setPen(Qt::NoPen);
        p->setBrush(t.fill3);
        p->drawPath(rounded(shape, radius));
        p->restore();

        // Hairline divider between two unselected segments.
        if (!selected && !last && opt->selectedPosition != QStyleOptionTab::NextIsSelected) {
            p->setPen(QPen(t.separator, 1.0));
            if (vertical)
                p->drawLine(QPointF(r.left() + 6, r.bottom() + 0.5), QPointF(r.right() - 6, r.bottom() + 0.5));
            else
                p->drawLine(QPointF(r.right() + 0.5, r.top() + 6), QPointF(r.right() + 0.5, r.bottom() - 6));
        }
    }

    const QRectF pill = r.adjusted(2, 2, -2, -2);
    const qreal pillRadius = qMax<qreal>(0.0, radius - 2.0);
    if (selected) {
        paintGlass(p, pill, pillRadius, 0.0, 0.0, isEnabled(opt));
    }
    else {
        // One animation channel per tab, keyed by the tab's position along the bar.
        const int channel = 1000 + (vertical ? opt->rect.y() : opt->rect.x());
        const qreal hv = anim(w, channel, hovered);
        if (hv > 0.001) {
            p->setPen(Qt::NoPen);
            p->setBrush(alpha(t.fill3, hv * (document ? 1.0 : 0.9)));
            p->drawPath(rounded(pill, pillRadius));
        }
    }
    p->restore();
}

void LucentStyle::paintMenuItem(const QStyleOptionMenuItem* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    if (opt->menuItemType == QStyleOptionMenuItem::Separator) {
        p->save();
        const QRectF r = opt->rect;
        const qreal y = qRound(r.center().y()) + 0.5;
        if (!opt->text.isEmpty()) {
            // Section header (QMenu::addSection).
            QFont f = opt->font;
            f.setPointSizeF(f.pointSizeF() * 0.9);
            f.setWeight(QFont::DemiBold);
            p->setFont(f);
            p->setPen(over(t.popup, t.secondaryLabel));
            p->drawText(r.adjusted(12, 0, -12, 0), Qt::AlignVCenter | Qt::AlignLeft, opt->text);
        }
        else {
            p->setPen(QPen(over(t.popup, t.separator), 1.0));
            p->drawLine(QPointF(r.left() + 10, y), QPointF(r.right() - 10, y));
        }
        p->restore();
        return;
    }

    const bool enabled = isEnabled(opt);
    const bool selected = (opt->state & State_Selected) && enabled;
    const QRectF r = QRectF(opt->rect);

    if (selected) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(t.accent);
        p->drawPath(rounded(r.adjusted(0, 0.5, 0, -0.5), 6.0));
        p->restore();
    }

    QStyleOptionMenuItem copy(*opt);
    copy.state &= ~State_Selected;
    const QColor textColor = selected ? t.onAccent : (enabled ? over(t.popup, t.label) : over(t.popup, t.tertiaryLabel));
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText, QPalette::HighlightedText})
            copy.palette.setColor(group, role, textColor);
    }
    // Shortcut text: lighter, as in macOS menus.
    const bool checked = copy.checkType != QStyleOptionMenuItem::NotCheckable && copy.checked;
    copy.checkType = QStyleOptionMenuItem::NotCheckable;
    copy.checked = false;

    if (checked) {
        if (copy.icon.isNull()) {
            QRectF cr(0, 0, 12, 12);
            cr.moveCenter(QPointF(r.left() + 13, r.center().y()));
            paintCheckMark(p, cr, textColor, 1.7);
        }
        else {
            const qreal s = r.height() - 4;
            QRectF ir(r.left() + 3, r.top() + 2, s, s);
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(Qt::NoPen);
            p->setBrush(selected ? alpha(t.onAccent, 0.25) : alpha(t.accent, 0.22));
            p->drawPath(rounded(ir, 5));
            p->restore();
        }
    }
    QProxyStyle::drawControl(CE_MenuItem, &copy, p, w);
}

void LucentStyle::drawControl(ControlElement ce, const QStyleOption* opt, QPainter* p,
                              const QWidget* w) const
{
    const Theme& t = m_theme;
    switch (ce) {
        case CE_PushButtonLabel: {
            if (const auto* b = qstyleoption_cast<const QStyleOptionButton*>(opt)) {
                const bool accentFill = isEnabled(opt) && !(b->features & QStyleOptionButton::Flat)
                    && ((b->features & QStyleOptionButton::DefaultButton) || isOn(opt));
                if (accentFill) {
                    QStyleOptionButton copy(*b);
                    copy.palette.setColor(QPalette::ButtonText, t.onAccent);
                    QProxyStyle::drawControl(ce, &copy, p, w);
                    return;
                }
            }
            break;
        }

        case CE_TabBarTabShape:
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(opt)) {
                paintTab(tab, p, w);
                return;
            }
            break;

        case CE_TabBarTabLabel:
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(opt)) {
                QStyleOptionTab copy(*tab);
                const bool selected = opt->state & State_Selected;
                const QColor c = selected ? over(t.window, t.label) : over(t.window, t.secondaryLabel);
                copy.palette.setColor(QPalette::WindowText, c);
                copy.palette.setColor(QPalette::ButtonText, c);
                QProxyStyle::drawControl(ce, &copy, p, w);
                return;
            }
            break;

        case CE_MenuItem:
            if (const auto* mi = qstyleoption_cast<const QStyleOptionMenuItem*>(opt)) {
                paintMenuItem(mi, p, w);
                return;
            }
            break;

        case CE_MenuEmptyArea:
        case CE_MenuBarEmptyArea:
        case CE_ToolBar:
        case CE_Splitter:
        case CE_SizeGrip:
        case CE_FocusFrame:
            return;

        case CE_MenuBarItem:
            if (const auto* mi = qstyleoption_cast<const QStyleOptionMenuItem*>(opt)) {
                const bool active = (opt->state & State_Selected) && isEnabled(opt);
                const bool down = active && isSunken(opt);
                if (active) {
                    p->save();
                    p->setRenderHint(QPainter::Antialiasing, true);
                    p->setPen(Qt::NoPen);
                    p->setBrush(down ? t.fill : t.fill3);
                    p->drawPath(rounded(QRectF(opt->rect).adjusted(1, 2, -1, -2), 6.0));
                    p->restore();
                }
                QStyleOptionMenuItem copy(*mi);
                copy.state &= ~(State_Selected | State_Sunken);
                const QColor c = isEnabled(opt) ? over(t.window, t.label) : over(t.window, t.tertiaryLabel);
                copy.palette.setColor(QPalette::ButtonText, c);
                copy.palette.setColor(QPalette::WindowText, c);
                copy.palette.setColor(QPalette::Text, c);
                QProxyStyle::drawControl(ce, &copy, p, w);
                return;
            }
            break;

        case CE_ProgressBar:
            if (const auto* pb = qstyleoption_cast<const QStyleOptionProgressBar*>(opt)) {
                QStyleOptionProgressBar sub(*pb);
                sub.rect = proxy()->subElementRect(SE_ProgressBarGroove, pb, w);
                proxy()->drawControl(CE_ProgressBarGroove, &sub, p, w);
                sub.rect = proxy()->subElementRect(SE_ProgressBarContents, pb, w);
                proxy()->drawControl(CE_ProgressBarContents, &sub, p, w);
                if (pb->textVisible) {
                    sub.rect = proxy()->subElementRect(SE_ProgressBarLabel, pb, w);
                    proxy()->drawControl(CE_ProgressBarLabel, &sub, p, w);
                }
                return;
            }
            break;

        case CE_ProgressBarLabel:
            if (const auto* pb = qstyleoption_cast<const QStyleOptionProgressBar*>(opt)) {
                if (!(opt->state & State_Horizontal))
                    break;
                p->save();
                p->setPen(over(t.window, isEnabled(opt) ? t.secondaryLabel : t.tertiaryLabel));
                p->drawText(opt->rect, Qt::AlignVCenter | Qt::AlignRight, pb->text);
                p->restore();
                return;
            }
            break;

        case CE_ProgressBarGroove: {
            const QRectF r = opt->rect;
            const bool horizontal = opt->state & State_Horizontal;
            QRectF track = horizontal ? QRectF(r.left(), r.center().y() - 3, r.width(), 6)
                                      : QRectF(r.center().x() - 3, r.top(), 6, r.height());
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(Qt::NoPen);
            p->setBrush(t.fill2);
            p->drawPath(rounded(track, 3));
            p->restore();
            return;
        }

        case CE_ProgressBarContents:
            if (const auto* pb = qstyleoption_cast<const QStyleOptionProgressBar*>(opt)) {
                const qint64 range = qint64(pb->maximum) - pb->minimum;
                const bool horizontal = opt->state & State_Horizontal;
                const QRectF r = opt->rect;
                QRectF track = horizontal ? QRectF(r.left(), r.center().y() - 3, r.width(), 6)
                                          : QRectF(r.center().x() - 3, r.top(), 6, r.height());
                p->save();
                p->setRenderHint(QPainter::Antialiasing, true);
                p->setPen(Qt::NoPen);
                if (range <= 0) {
                    // Busy indicator without timer: a soft tinted track.
                    p->setBrush(alpha(t.accent, 0.45));
                    p->drawPath(rounded(track, 3));
                }
                else {
                    const qreal frac = qBound<qreal>(0.0, qreal(pb->progress - pb->minimum) / qreal(range), 1.0);
                    QRectF fill = track;
                    const bool inverted = pb->invertedAppearance != (opt->direction == Qt::RightToLeft && horizontal);
                    if (horizontal) {
                        fill.setWidth(qMax<qreal>(6.0, track.width() * frac));
                        if (inverted)
                            fill.moveRight(track.right());
                    }
                    else {
                        fill.setHeight(qMax<qreal>(6.0, track.height() * frac));
                        if (!(pb->bottomToTop) == inverted)
                            fill.moveBottom(track.bottom());
                    }
                    if (frac > 0.0) {
                        QLinearGradient g(fill.topLeft(), fill.bottomLeft());
                        g.setColorAt(0, t.accent.lighter(110));
                        g.setColorAt(1, t.accent);
                        p->setBrush(isEnabled(opt) ? QBrush(g) : QBrush(t.fill));
                        p->drawPath(rounded(fill, 3));
                    }
                }
                p->restore();
                return;
            }
            break;

        case CE_HeaderSection:
        case CE_HeaderEmptyArea: {
            const QRectF r = opt->rect;
            p->save();
            p->fillRect(r, opt->palette.color(QPalette::Base));
            if (isSunken(opt))
                p->fillRect(r, t.fill4);
            p->setPen(QPen(over(opt->palette.color(QPalette::Base), t.separator), 1.0));
            p->drawLine(QPointF(r.left(), r.bottom() + 0.5 - 1), QPointF(r.right() + 1, r.bottom() + 0.5 - 1));
            if (ce == CE_HeaderSection) {
                const auto* h = qstyleoption_cast<const QStyleOptionHeader*>(opt);
                const bool last = h && (h->position == QStyleOptionHeader::End
                                        || h->position == QStyleOptionHeader::OnlyOneSection);
                if (!last && (!h || h->orientation == Qt::Horizontal))
                    p->drawLine(QPointF(r.right() + 0.5, r.top() + 5), QPointF(r.right() + 0.5, r.bottom() - 5));
            }
            p->restore();
            return;
        }

        case CE_DockWidgetTitle:
            if (const auto* d = qstyleoption_cast<const QStyleOptionDockWidget*>(opt)) {
                if (d->verticalTitleBar)
                    break;
                const QRect tr = proxy()->subElementRect(SE_DockWidgetTitleBarText, opt, w).adjusted(4, 0, -2, 0);
                p->save();
                QFont f = p->font();
                f.setWeight(QFont::DemiBold);
                p->setFont(f);
                p->setPen(over(t.window, t.secondaryLabel));
                const QString text = QFontMetrics(f).elidedText(d->title, Qt::ElideRight, tr.width());
                p->drawText(tr, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextShowMnemonic, text);
                p->restore();
                return;
            }
            break;

        case CE_RubberBand: {
            p->save();
            p->setRenderHint(QPainter::Antialiasing, true);
            p->setPen(QPen(alpha(t.accent, 0.75), 1.0));
            p->setBrush(alpha(t.accent, 0.15));
            p->drawPath(rounded(QRectF(opt->rect).adjusted(0.5, 0.5, -0.5, -0.5), 3));
            p->restore();
            return;
        }

        case CE_ShapedFrame:
            if (const auto* f = qstyleoption_cast<const QStyleOptionFrame*>(opt)) {
                if (f->frameShape == QFrame::HLine || f->frameShape == QFrame::VLine) {
                    p->save();
                    p->setPen(QPen(over(t.window, t.separator), 1.0));
                    const QRectF r = opt->rect;
                    if (f->frameShape == QFrame::HLine) {
                        const qreal y = qRound(r.center().y()) + 0.5;
                        p->drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
                    }
                    else {
                        const qreal x = qRound(r.center().x()) + 0.5;
                        p->drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
                    }
                    p->restore();
                    return;
                }
            }
            break;

        default:
            break;
    }
    QProxyStyle::drawControl(ce, opt, p, w);
}

// ---------------------------------------------------------------------------------------------
// complex controls
// ---------------------------------------------------------------------------------------------
void LucentStyle::paintScrollBar(const QStyleOptionSlider* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    const bool horizontal = opt->orientation == Qt::Horizontal;
    const bool hovered = isHovered(opt);
    const bool pressed = isSunken(opt) && (opt->activeSubControls & SC_ScrollBarSlider);
    const qreal h = anim(w, ScrollHover, hovered || pressed, 180);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    const QRectF groove = opt->rect;
    if (h > 0.01) {
        p->setBrush(alpha(t.fill4, h));
        p->drawRect(groove);
        p->setPen(QPen(alpha(t.separator, h), 1.0));
        if (horizontal)
            p->drawLine(QPointF(groove.left(), groove.top() + 0.5), QPointF(groove.right(), groove.top() + 0.5));
        else
            p->drawLine(QPointF(groove.left() + 0.5, groove.top()), QPointF(groove.left() + 0.5, groove.bottom()));
        p->setPen(Qt::NoPen);
    }
    if (opt->maximum > opt->minimum) {
        const QRectF s = subControlRect(CC_ScrollBar, opt, SC_ScrollBarSlider, w);
        const qreal thick = 6.0 + 3.0 * h;
        QRectF knob;
        if (horizontal)
            knob = QRectF(s.left() + 2, groove.bottom() + 1 - 2.5 - thick, s.width() - 4, thick);
        else
            knob = QRectF(groove.right() + 1 - 2.5 - thick, s.top() + 2, thick, s.height() - 4);
        QColor c = t.dark ? QColor(255, 255, 255) : QColor(0, 0, 0);
        c.setAlphaF(float(0.30 + 0.14 * h + (pressed ? 0.12 : 0.0)));
        if (!isEnabled(opt))
            c.setAlphaF(0.12f);
        p->setBrush(c);
        p->drawPath(rounded(knob, thick / 2.0));
    }
    p->restore();
}

void LucentStyle::paintSlider(const QStyleOptionSlider* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    const bool horizontal = opt->orientation == Qt::Horizontal;
    const bool enabled = isEnabled(opt);
    const QRectF groove = subControlRect(CC_Slider, opt, SC_SliderGroove, w);
    const QRectF handle = subControlRect(CC_Slider, opt, SC_SliderHandle, w);
    const QPointF hc = handle.center();

    if (opt->subControls & SC_SliderTickmarks) {
        QStyleOptionSlider ticks(*opt);
        ticks.subControls = SC_SliderTickmarks;
        QProxyStyle::drawComplexControl(CC_Slider, &ticks, p, w);
    }

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    if (opt->subControls & SC_SliderGroove) {
        const qreal th = 4.0;
        QRectF track = horizontal ? QRectF(groove.left() + 2, hc.y() - th / 2, groove.width() - 4, th)
                                  : QRectF(hc.x() - th / 2, groove.top() + 2, th, groove.height() - 4);
        p->setBrush(t.fill2);
        p->drawPath(rounded(track, th / 2));
        QRectF filled = track;
        if (horizontal) {
            const bool fromRight = opt->upsideDown != (opt->direction == Qt::RightToLeft);
            if (fromRight)
                filled.setLeft(hc.x());
            else
                filled.setRight(hc.x());
        }
        else {
            if (opt->upsideDown)
                filled.setBottom(hc.y());
            else
                filled.setTop(hc.y());
        }
        p->setBrush(enabled ? t.accent : t.fill);
        p->drawPath(rounded(filled, th / 2));
    }
    if (opt->subControls & SC_SliderHandle) {
        const qreal d = qMin(handle.width(), handle.height()) - 2.0;
        QRectF knob(0, 0, d, d);
        knob.moveCenter(hc);
        const qreal hover = anim(w, Hover, isHovered(opt) && (opt->activeSubControls & SC_SliderHandle));
        const qreal press = anim(w, Press, isSunken(opt) && (opt->activeSubControls & SC_SliderHandle), 70);
        if (enabled) {
            p->setBrush(alpha(QColor(0, 0, 0), t.dark ? 0.45 : 0.14));
            p->drawEllipse(knob.translated(0, 0.8).adjusted(-0.3, -0.3, 0.3, 0.3));
            p->setBrush(alpha(QColor(0, 0, 0), t.dark ? 0.25 : 0.06));
            p->drawEllipse(knob.translated(0, 1.6).adjusted(-0.8, -0.8, 0.8, 0.8));
        }
        QColor kc = enabled ? t.knob : over(t.window, t.fill);
        kc = mix(kc, kc.darker(108), press);
        p->setBrush(kc);
        p->drawEllipse(knob);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(alpha(QColor(0, 0, 0), t.dark ? 0.35 : 0.12 + 0.06 * hover), 1.0));
        p->drawEllipse(knob.adjusted(0.5, 0.5, -0.5, -0.5));
        if (keyboardFocus(opt)) {
            p->setPen(QPen(m_theme.focusRing, 3.0));
            p->drawEllipse(knob.adjusted(-1, -1, 1, 1));
        }
    }
    p->restore();
}

void LucentStyle::paintComboBox(const QStyleOptionComboBox* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    const bool enabled = isEnabled(opt);
    const QRectF r = QRectF(opt->rect).adjusted(1.5, 1.0, -1.5, -2.0);
    const QRectF arrow = subControlRect(CC_ComboBox, opt, SC_ComboBoxArrow, w);
    const QColor chev = enabled ? over(t.window, t.secondaryLabel) : over(t.window, t.tertiaryLabel);

    if (!opt->editable) {
        if (opt->frame) {
            const qreal hover = anim(w, Hover, isHovered(opt));
            const qreal press = anim(w, Press, isSunken(opt) || isOn(opt), 70);
            paintGlass(p, r, controlRadius(r.height()), hover, press, enabled);
            if (keyboardFocus(opt))
                paintFocusRing(p, r, controlRadius(r.height()), 1.0);
        }
        // Pop-up button indicator: stacked up/down chevrons.
        const QPointF c = arrow.center();
        paintChevron(p, QRectF(c.x() - 5, c.y() - 7, 10, 8), Qt::UpArrow, chev, 1.5);
        paintChevron(p, QRectF(c.x() - 5, c.y() - 1, 10, 8), Qt::DownArrow, chev, 1.5);
        return;
    }

    const qreal focus = anim(w, Focus, opt->state & State_HasFocus, 160);
    if (opt->frame)
        paintField(p, r, kFieldRadius, enabled, focus, opt->palette.color(QPalette::Base));
    p->save();
    p->setPen(QPen(t.separator, 1.0));
    const qreal x = (opt->direction == Qt::RightToLeft ? arrow.right() + 1 : arrow.left()) - 0.5;
    p->drawLine(QPointF(x, r.top() + 5), QPointF(x, r.bottom() - 5));
    p->restore();
    if (isSunken(opt) && (opt->activeSubControls & SC_ComboBoxArrow)) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(t.fill3);
        p->drawPath(rounded(arrow.adjusted(1, 2, -2, -2), 4));
        p->restore();
    }
    paintChevron(p, arrow, Qt::DownArrow, chev, 1.5);
}

void LucentStyle::paintSpinBox(const QStyleOptionSpinBox* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    const bool enabled = isEnabled(opt);
    const QRectF r = QRectF(opt->rect).adjusted(1, 1, -1, -1);
    if (opt->frame) {
        const qreal focus = anim(w, Focus, opt->state & State_HasFocus, 160);
        paintField(p, r, kFieldRadius, enabled, focus, opt->palette.color(QPalette::Base));
    }
    if (opt->buttonSymbols == QAbstractSpinBox::NoButtons)
        return;

    const QRectF up = subControlRect(CC_SpinBox, opt, SC_SpinBoxUp, w);
    const QRectF down = subControlRect(CC_SpinBox, opt, SC_SpinBoxDown, w);
    const QRectF stepper = up.united(down);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    p->setBrush(t.fill4);
    p->drawPath(rounded(stepper, qMin<qreal>(5.0, stepper.width() / 2)));
    if (isSunken(opt)) {
        p->setBrush(t.fill2);
        if (opt->activeSubControls & SC_SpinBoxUp)
            p->drawPath(rounded(up, 4));
        else if (opt->activeSubControls & SC_SpinBoxDown)
            p->drawPath(rounded(down, 4));
    }
    p->restore();

    const bool plusMinus = opt->buttonSymbols == QAbstractSpinBox::PlusMinus;
    const QColor on = over(opt->palette.color(QPalette::Base), t.secondaryLabel);
    const QColor off = over(opt->palette.color(QPalette::Base), t.tertiaryLabel);
    const QColor upC = enabled && (opt->stepEnabled & QAbstractSpinBox::StepUpEnabled) ? on : off;
    const QColor downC = enabled && (opt->stepEnabled & QAbstractSpinBox::StepDownEnabled) ? on : off;
    if (plusMinus) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        auto cross = [&](const QRectF& rr, const QColor& c, bool vertical) {
            const QPointF ctr = rr.center();
            p->setPen(QPen(c, 1.4, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(ctr + QPointF(-3, 0), ctr + QPointF(3, 0));
            if (vertical)
                p->drawLine(ctr + QPointF(0, -3), ctr + QPointF(0, 3));
        };
        cross(up, upC, true);
        cross(down, downC, false);
        p->restore();
    }
    else {
        paintChevron(p, up.adjusted(2, 1, -2, 1), Qt::UpArrow, upC, 1.4);
        paintChevron(p, down.adjusted(2, -1, -2, -1), Qt::DownArrow, downC, 1.4);
    }
}

void LucentStyle::paintGroupBox(const QStyleOptionGroupBox* opt, QPainter* p, const QWidget* w) const
{
    const Theme& t = m_theme;
    if (opt->subControls & SC_GroupBoxFrame) {
        const QRectF frame = subControlRect(CC_GroupBox, opt, SC_GroupBoxFrame, w);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        if (opt->features & QStyleOptionFrame::Flat) {
            p->setPen(QPen(t.separator, 1.0));
            p->drawLine(QPointF(frame.left(), frame.top() + 0.5), QPointF(frame.right(), frame.top() + 0.5));
        }
        else {
            p->setPen(QPen(t.separator, 1.0));
            p->setBrush(t.groupFill);
            p->drawPath(rounded(frame.adjusted(0.5, 0.5, -0.5, -0.5), kPanelRadius));
        }
        p->restore();
    }
    if (opt->subControls & SC_GroupBoxCheckBox) {
        QStyleOptionButton box;
        box.QStyleOption::operator=(*opt);
        box.rect = subControlRect(CC_GroupBox, opt, SC_GroupBoxCheckBox, w);
        box.state &= ~(State_Sunken | State_MouseOver);
        if (opt->activeSubControls & SC_GroupBoxCheckBox) {
            box.state |= opt->state & (State_Sunken | State_MouseOver);
        }
        proxy()->drawPrimitive(PE_IndicatorCheckBox, &box, p, w);
    }
    if ((opt->subControls & SC_GroupBoxLabel) && !opt->text.isEmpty()) {
        QRect label = subControlRect(CC_GroupBox, opt, SC_GroupBoxLabel, w);
        if (opt->subControls & SC_GroupBoxCheckBox) {
            const int cw = proxy()->pixelMetric(PM_IndicatorWidth, opt, w)
                + proxy()->pixelMetric(PM_CheckBoxLabelSpacing, opt, w);
            label.adjust(cw, 0, 0, 0);
        }
        p->save();
        QColor c = isEnabled(opt) ? over(t.window, t.label) : over(t.window, t.tertiaryLabel);
        if (opt->textColor.isValid() && opt->textColor != opt->palette.color(QPalette::WindowText))
            c = opt->textColor;
        p->setPen(c);
        p->drawText(label, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic, opt->text);
        p->restore();
    }
}

void LucentStyle::drawComplexControl(ComplexControl cc, const QStyleOptionComplex* opt, QPainter* p,
                                     const QWidget* w) const
{
    switch (cc) {
        case CC_ScrollBar:
            if (const auto* s = qstyleoption_cast<const QStyleOptionSlider*>(opt)) {
                paintScrollBar(s, p, w);
                return;
            }
            break;
        case CC_Slider:
            if (const auto* s = qstyleoption_cast<const QStyleOptionSlider*>(opt)) {
                paintSlider(s, p, w);
                return;
            }
            break;
        case CC_ComboBox:
            if (const auto* c = qstyleoption_cast<const QStyleOptionComboBox*>(opt)) {
                paintComboBox(c, p, w);
                return;
            }
            break;
        case CC_SpinBox:
            if (const auto* s = qstyleoption_cast<const QStyleOptionSpinBox*>(opt)) {
                paintSpinBox(s, p, w);
                return;
            }
            break;
        case CC_GroupBox:
            if (const auto* g = qstyleoption_cast<const QStyleOptionGroupBox*>(opt)) {
                paintGroupBox(g, p, w);
                return;
            }
            break;
        default:
            break;
    }
    QProxyStyle::drawComplexControl(cc, opt, p, w);
}

// ---------------------------------------------------------------------------------------------
// geometry
// ---------------------------------------------------------------------------------------------
QRect LucentStyle::subControlRect(ComplexControl cc, const QStyleOptionComplex* opt, SubControl sc,
                                  const QWidget* w) const
{
    switch (cc) {
        case CC_ScrollBar:
            if (const auto* s = qstyleoption_cast<const QStyleOptionSlider*>(opt)) {
                const QRect r = s->rect;
                const bool horizontal = s->orientation == Qt::Horizontal;
                const int maxlen = horizontal ? r.width() : r.height();
                const qint64 range = qint64(s->maximum) - s->minimum;
                int len = maxlen;
                if (range > 0) {
                    len = int((qint64(s->pageStep) * maxlen) / (range + s->pageStep));
                    const int minLen = proxy()->pixelMetric(PM_ScrollBarSliderMin, s, w);
                    len = qBound(qMin(minLen, maxlen), len, maxlen);
                }
                const int start = range > 0
                    ? sliderPositionFromValue(s->minimum, s->maximum, s->sliderPosition, maxlen - len, s->upsideDown)
                    : 0;
                QRect out;
                switch (sc) {
                    case SC_ScrollBarGroove:
                        out = r;
                        break;
                    case SC_ScrollBarSlider:
                        out = horizontal ? QRect(r.x() + start, r.y(), len, r.height())
                                         : QRect(r.x(), r.y() + start, r.width(), len);
                        break;
                    case SC_ScrollBarSubPage:
                        out = horizontal ? QRect(r.x(), r.y(), start, r.height())
                                         : QRect(r.x(), r.y(), r.width(), start);
                        break;
                    case SC_ScrollBarAddPage:
                        out = horizontal ? QRect(r.x() + start + len, r.y(), maxlen - start - len, r.height())
                                         : QRect(r.x(), r.y() + start + len, r.width(), maxlen - start - len);
                        break;
                    default: // no step arrows
                        return QRect();
                }
                return visualRect(s->direction, r, out);
            }
            break;

        case CC_ComboBox:
            if (const auto* c = qstyleoption_cast<const QStyleOptionComboBox*>(opt)) {
                const QRect r = c->rect;
                const int aw = c->editable ? 22 : 20;
                QRect out;
                switch (sc) {
                    case SC_ComboBoxFrame:
                    case SC_ComboBoxListBoxPopup:
                        out = r;
                        break;
                    case SC_ComboBoxArrow:
                        out = QRect(r.right() - aw - (c->editable ? 1 : 3), r.top() + 1, aw, r.height() - 3);
                        break;
                    case SC_ComboBoxEditField:
                        out = c->editable ? QRect(r.left() + 6, r.top() + 3, r.width() - aw - 10, r.height() - 6)
                                          : QRect(r.left() + 10, r.top() + 2, r.width() - aw - 14, r.height() - 5);
                        break;
                    default:
                        return QProxyStyle::subControlRect(cc, opt, sc, w);
                }
                return visualRect(c->direction, r, out);
            }
            break;

        case CC_SpinBox:
            if (const auto* s = qstyleoption_cast<const QStyleOptionSpinBox*>(opt)) {
                const QRect r = s->rect;
                const int bw = s->buttonSymbols == QAbstractSpinBox::NoButtons ? 0 : 16;
                const int inner = r.height() - 8;
                QRect out;
                switch (sc) {
                    case SC_SpinBoxFrame:
                        out = r;
                        break;
                    case SC_SpinBoxUp:
                        if (!bw)
                            return QRect();
                        out = QRect(r.right() - bw - 3, r.top() + 4, bw, inner / 2);
                        break;
                    case SC_SpinBoxDown:
                        if (!bw)
                            return QRect();
                        out = QRect(r.right() - bw - 3, r.top() + 4 + inner / 2, bw, inner - inner / 2);
                        break;
                    case SC_SpinBoxEditField:
                        out = bw ? QRect(r.left() + 4, r.top() + 2, r.width() - bw - 9, r.height() - 4)
                                 : QRect(r.left() + 4, r.top() + 2, r.width() - 8, r.height() - 4);
                        break;
                    default:
                        return QProxyStyle::subControlRect(cc, opt, sc, w);
                }
                return visualRect(s->direction, r, out);
            }
            break;

        case CC_GroupBox:
            if (const auto* g = qstyleoption_cast<const QStyleOptionGroupBox*>(opt)) {
                const QRect r = g->rect;
                const bool checkable = g->subControls & SC_GroupBoxCheckBox;
                const bool hasTitle = !g->text.isEmpty() || checkable;
                const int iw = proxy()->pixelMetric(PM_IndicatorWidth, opt, w);
                const int ih = proxy()->pixelMetric(PM_IndicatorHeight, opt, w);
                const int th = hasTitle ? qMax(g->fontMetrics.height(), checkable ? ih : 0) : 0;
                const int cw = checkable ? iw + proxy()->pixelMetric(PM_CheckBoxLabelSpacing, opt, w) : 0;
                const int tw = g->text.isEmpty() ? 0 : g->fontMetrics.size(Qt::TextShowMnemonic, g->text).width() + 2;
                const QRect label(r.left() + 4, r.top(), qMin(cw + tw, r.width() - 8), th);
                const QRect frame = r.adjusted(0, hasTitle ? th + 4 : 0, 0, 0);
                QRect out;
                switch (sc) {
                    case SC_GroupBoxFrame:
                        out = frame;
                        break;
                    case SC_GroupBoxContents:
                        out = (g->features & QStyleOptionFrame::Flat) ? frame.adjusted(0, 2, 0, 0)
                                                                     : frame.adjusted(1, 1, -1, -1);
                        break;
                    case SC_GroupBoxLabel:
                        out = label;
                        break;
                    case SC_GroupBoxCheckBox:
                        if (!checkable)
                            return QRect();
                        out = QRect(label.left(), label.top() + (th - ih) / 2, iw, ih);
                        break;
                    default:
                        return QProxyStyle::subControlRect(cc, opt, sc, w);
                }
                return visualRect(g->direction, r, out);
            }
            break;

        default:
            break;
    }
    return QProxyStyle::subControlRect(cc, opt, sc, w);
}

QRect LucentStyle::subElementRect(SubElement se, const QStyleOption* opt, const QWidget* w) const
{
    switch (se) {
        case SE_ProgressBarGroove:
        case SE_ProgressBarContents:
        case SE_ProgressBarLabel:
            if (const auto* pb = qstyleoption_cast<const QStyleOptionProgressBar*>(opt)) {
                const bool horizontal = opt->state & State_Horizontal;
                QRect r = opt->rect;
                if (!horizontal || !pb->textVisible)
                    return se == SE_ProgressBarLabel ? r : r;
                const int lw = opt->fontMetrics.horizontalAdvance(QStringLiteral("100%")) + 10;
                QRect label(r.right() - lw + 1, r.top(), lw, r.height());
                QRect bar(r.left(), r.top(), r.width() - lw, r.height());
                return visualRect(opt->direction, r, se == SE_ProgressBarLabel ? label : bar);
            }
            break;
        case SE_LineEditContents: {
            QRect r = QProxyStyle::subElementRect(se, opt, w);
            const auto* f = qstyleoption_cast<const QStyleOptionFrame*>(opt);
            if (f && f->lineWidth > 0)
                r.adjust(2, 0, -2, 0);
            return r;
        }
        default:
            break;
    }
    return QProxyStyle::subElementRect(se, opt, w);
}

QSize LucentStyle::sizeFromContents(ContentsType ct, const QStyleOption* opt, const QSize& size,
                                    const QWidget* w) const
{
    QSize s = QProxyStyle::sizeFromContents(ct, opt, size, w);
    const int fh = opt ? opt->fontMetrics.height() : 14;
    switch (ct) {
        case CT_PushButton:
            if (const auto* b = qstyleoption_cast<const QStyleOptionButton*>(opt)) {
                if (!(b->features & QStyleOptionButton::Flat))
                    s.setHeight(qMax(s.height(), fh + 13));
                if (!b->text.isEmpty())
                    s.setWidth(qMax(s.width(), 64));
            }
            break;
        case CT_ComboBox:
            s = QSize(s.width() + 10, qMax(s.height(), fh + 13));
            break;
        case CT_SpinBox:
            s = QSize(s.width() + 6, qMax(s.height(), fh + 11));
            break;
        case CT_LineEdit:
            s.setHeight(qMax(s.height(), fh + 11));
            break;
        case CT_MenuItem:
            if (const auto* mi = qstyleoption_cast<const QStyleOptionMenuItem*>(opt)) {
                if (mi->menuItemType == QStyleOptionMenuItem::Separator)
                    s.setHeight(mi->text.isEmpty() ? 9 : fh + 8);
                else
                    s.setHeight(qMax(s.height() + 2, fh + 8));
                s.setWidth(s.width() + 8);
            }
            break;
        case CT_MenuBarItem:
            s += QSize(10, 4);
            break;
        case CT_HeaderSection:
            s.setHeight(s.height() + 4);
            break;
        case CT_TabBarTab:
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(opt)) {
                const bool vertical = tab->shape == QTabBar::RoundedWest || tab->shape == QTabBar::RoundedEast
                    || tab->shape == QTabBar::TriangularWest || tab->shape == QTabBar::TriangularEast;
                if (vertical)
                    s.setWidth(qMax(s.width(), fh + 14));
                else
                    s.setHeight(qMax(s.height(), fh + 14));
            }
            break;
        default:
            break;
    }
    return s;
}

int LucentStyle::pixelMetric(PixelMetric pm, const QStyleOption* opt, const QWidget* w) const
{
    switch (pm) {
        case PM_ButtonMargin: return 10;
        case PM_ButtonShiftHorizontal:
        case PM_ButtonShiftVertical: return 0;
        case PM_ScrollBarExtent: return 12;
        case PM_ScrollBarSliderMin: return 32;
        case PM_SliderThickness: return 22;
        case PM_SliderLength: return 20;
        case PM_SliderControlThickness: return 20;
        case PM_IndicatorWidth:
        case PM_IndicatorHeight:
        case PM_ExclusiveIndicatorWidth:
        case PM_ExclusiveIndicatorHeight: return 16;
        case PM_CheckBoxLabelSpacing:
        case PM_RadioButtonLabelSpacing: return 7;
        case PM_TabBarTabHSpace: return 22;
        case PM_TabBarTabVSpace: return 8;
        case PM_TabBarTabShiftHorizontal:
        case PM_TabBarTabShiftVertical: return 0;
        case PM_TabBarBaseOverlap:
        case PM_TabBarBaseHeight: return 0;
        case PM_TabCloseIndicatorWidth:
        case PM_TabCloseIndicatorHeight: return 16;
        case PM_MenuHMargin:
        case PM_MenuVMargin: return 5;
        case PM_MenuPanelWidth: return 1;
        case PM_MenuBarItemSpacing: return 2;
        case PM_MenuBarHMargin: return 4;
        case PM_MenuBarVMargin: return 2;
        case PM_MenuBarPanelWidth: return 0;
        case PM_ToolBarItemSpacing: return 2;
        case PM_ToolBarItemMargin: return 2;
        case PM_ToolBarFrameWidth: return 2;
        case PM_ToolBarHandleExtent: return 10;
        case PM_ToolBarSeparatorExtent: return 11;
        case PM_DockWidgetTitleMargin: return 6;
        case PM_DockWidgetTitleBarButtonMargin: return 4;
        case PM_DockWidgetFrameWidth: return 1;
        case PM_HeaderMargin: return 6;
        case PM_ToolTipLabelFrameWidth: return 6;
        default: break;
    }
    return QProxyStyle::pixelMetric(pm, opt, w);
}

int LucentStyle::styleHint(StyleHint sh, const QStyleOption* opt, const QWidget* w,
                           QStyleHintReturn* ret) const
{
    switch (sh) {
        case SH_DialogButtonBox_ButtonsHaveIcons: return 0;
        case SH_EtchDisabledText:
        case SH_DitherDisabledText: return 0;
        case SH_Widget_Animation_Duration: return m_animator->isEnabled() ? 140 : 0;
        case SH_Slider_AbsoluteSetButtons: return Qt::LeftButton;
        case SH_ComboBox_Popup: return 1;
        case SH_TabBar_Alignment:
            // Segmented controls are centred, as in Apple's tab views.
            if (const auto* tw = qobject_cast<const QTabWidget*>(w); tw && !tw->documentMode())
                return Qt::AlignCenter;
            break;
        case SH_Menu_Mask:
        case SH_ToolTip_Mask:
            if (auto* mask = qstyleoption_cast<QStyleHintReturnMask*>(ret)) {
                const bool translucent = w && w->testAttribute(Qt::WA_TranslucentBackground);
                if (!translucent && opt) {
                    mask->region = roundedRegion(opt->rect, sh == SH_Menu_Mask ? kMenuRadius : 7.0);
                    return 1;
                }
            }
            return 0;
        default:
            break;
    }
    return QProxyStyle::styleHint(sh, opt, w, ret);
}

} // namespace Lucent
