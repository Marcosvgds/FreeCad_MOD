// SPDX-License-Identifier: LGPL-2.1-or-later
// Lucent UI — a Qt widget style inspired by Apple's Human Interface Guidelines
// ("glass" materials, capsule controls, semantic colours).
//
// Implemented as a QProxyStyle over Qt's built-in Fusion style: everything Lucent
// does not draw itself falls back to Fusion, so unknown widgets keep working.

#pragma once

#include <QPointer>
#include <QProxyStyle>

#include "LucentTheme.h"

class QStyleOptionSlider;
class QStyleOptionComboBox;
class QStyleOptionSpinBox;
class QStyleOptionGroupBox;
class QStyleOptionTab;
class QStyleOptionMenuItem;

namespace Lucent {

class Animator;

class LucentStyle : public QProxyStyle
{
    Q_OBJECT
public:
    LucentStyle();
    ~LucentStyle() override;

    const Theme& theme() const { return m_theme; }

    // QStyle
    QPalette standardPalette() const override;
    void polish(QPalette& pal) override;
    void polish(QApplication* app) override;
    void unpolish(QApplication* app) override;
    void polish(QWidget* w) override;
    void unpolish(QWidget* w) override;

    void drawPrimitive(PrimitiveElement pe, const QStyleOption* opt, QPainter* p,
                       const QWidget* w = nullptr) const override;
    void drawControl(ControlElement ce, const QStyleOption* opt, QPainter* p,
                     const QWidget* w = nullptr) const override;
    void drawComplexControl(ComplexControl cc, const QStyleOptionComplex* opt, QPainter* p,
                            const QWidget* w = nullptr) const override;

    QRect subControlRect(ComplexControl cc, const QStyleOptionComplex* opt, SubControl sc,
                         const QWidget* w = nullptr) const override;
    QRect subElementRect(SubElement se, const QStyleOption* opt,
                         const QWidget* w = nullptr) const override;
    QSize sizeFromContents(ContentsType ct, const QStyleOption* opt, const QSize& size,
                           const QWidget* w = nullptr) const override;
    int pixelMetric(PixelMetric pm, const QStyleOption* opt = nullptr,
                    const QWidget* w = nullptr) const override;
    int styleHint(StyleHint sh, const QStyleOption* opt = nullptr, const QWidget* w = nullptr,
                  QStyleHintReturn* ret = nullptr) const override;

protected:
    // Watches qApp dynamic properties "lucent.*" so settings apply live.
    bool eventFilter(QObject* obj, QEvent* event) override;

public Q_SLOTS:
    // Re-reads appearance / accent settings and re-applies the palette.
    void refreshTheme();

private:
    bool translucentPopups() const;
    bool isApplicationStyle() const;
    void applyHostProperties(QWidget* w) const;
    static QPalette systemPalette();
    qreal anim(const QWidget* w, int channel, bool on, int ms = 140) const;

    // Painters
    void paintGlass(QPainter* p, const QRectF& r, qreal radius, qreal hover, qreal press,
                    bool enabled) const;
    void paintAccent(QPainter* p, const QRectF& r, qreal radius, qreal hover, qreal press,
                     bool enabled) const;
    void paintField(QPainter* p, const QRectF& r, qreal radius, bool enabled, qreal focus,
                    const QColor& fill) const;
    void paintFocusRing(QPainter* p, const QRectF& r, qreal radius, qreal level) const;
    void paintChevron(QPainter* p, const QRectF& r, Qt::ArrowType dir, const QColor& c,
                      qreal width = 1.6) const;
    void paintCheckMark(QPainter* p, const QRectF& r, const QColor& c, qreal width) const;
    void paintScrollBar(const QStyleOptionSlider* opt, QPainter* p, const QWidget* w) const;
    void paintSlider(const QStyleOptionSlider* opt, QPainter* p, const QWidget* w) const;
    void paintComboBox(const QStyleOptionComboBox* opt, QPainter* p, const QWidget* w) const;
    void paintSpinBox(const QStyleOptionSpinBox* opt, QPainter* p, const QWidget* w) const;
    void paintGroupBox(const QStyleOptionGroupBox* opt, QPainter* p, const QWidget* w) const;
    void paintTab(const QStyleOptionTab* opt, QPainter* p, const QWidget* w) const;
    void paintMenuItem(const QStyleOptionMenuItem* opt, QPainter* p, const QWidget* w) const;

    Theme m_theme;
    Animator* m_animator = nullptr;
};

} // namespace Lucent
