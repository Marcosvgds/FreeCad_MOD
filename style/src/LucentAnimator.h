// SPDX-License-Identifier: LGPL-2.1-or-later
// Lucent UI — state-driven micro-animations.
//
// The style asks "what is the current level of channel X for widget W, given that
// the target state is T?". When T changes, a short eased animation is started
// from the current level to T and the widget is repainted on every frame.
// No event filters are needed: animations are created lazily from paint code.

#pragma once

#include <QHash>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QSet>

class QVariantAnimation;

namespace Lucent {

enum Channel : int {
    Hover = 0,
    Press = 1,
    Focus = 2,
    Checked = 3,
    ScrollHover = 4,
};

class Animator : public QObject
{
    Q_OBJECT
public:
    explicit Animator(QObject* parent = nullptr);
    ~Animator() override;

    // Returns the animated level (0..1) for `channel` of `target`. When `target`
    // is null or animations are disabled, returns `goal` immediately.
    qreal level(const QObject* target, int channel, qreal goal, int durationMs = 140);

    void setEnabled(bool on) { m_enabled = on; }
    bool isEnabled() const { return m_enabled; }

private:
    struct Entry
    {
        qreal goal = 0;
        qreal value = 0;
        QVariantAnimation* anim = nullptr;
    };
    using Key = QPair<const QObject*, int>;

    void forget(const QObject* obj);

    QHash<Key, Entry> m_entries;
    QSet<const QObject*> m_watched;
    bool m_enabled = true;
};

} // namespace Lucent
