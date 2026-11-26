// SPDX-License-Identifier: LGPL-2.1-or-later
#include "LucentAnimator.h"

#include <QEasingCurve>
#include <QVariantAnimation>
#include <QWidget>

namespace Lucent {

Animator::Animator(QObject* parent)
    : QObject(parent)
{
    m_enabled = qEnvironmentVariableIsEmpty("LUCENT_NO_ANIMATIONS");
}

Animator::~Animator()
{
    for (auto& e : m_entries) {
        if (e.anim) {
            e.anim->disconnect();
            e.anim->stop();
            delete e.anim;
        }
    }
}

qreal Animator::level(const QObject* target, int channel, qreal goal, int durationMs)
{
    if (!target || !m_enabled)
        return goal;

    const Key key(target, channel);
    auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        // First observation: start settled at the goal (no animation on first paint).
        Entry e;
        e.goal = goal;
        e.value = goal;
        m_entries.insert(key, e);
        if (!m_watched.contains(target)) {
            m_watched.insert(target);
            connect(const_cast<QObject*>(target), &QObject::destroyed, this,
                    [this, target]() { forget(target); });
        }
        return goal;
    }

    Entry& e = it.value();
    if (!qFuzzyCompare(e.goal + 1.0, goal + 1.0)) {
        e.goal = goal;
        if (!e.anim) {
            e.anim = new QVariantAnimation(this);
            e.anim->setEasingCurve(QEasingCurve::OutCubic);
            auto* widget = qobject_cast<QWidget*>(const_cast<QObject*>(target));
            connect(e.anim, &QVariantAnimation::valueChanged, this,
                    [this, key, widget](const QVariant& v) {
                        auto found = m_entries.find(key);
                        if (found != m_entries.end())
                            found->value = v.toReal();
                        if (widget)
                            widget->update();
                    });
        }
        e.anim->stop();
        e.anim->setDuration(durationMs);
        e.anim->setStartValue(e.value);
        e.anim->setEndValue(goal);
        e.anim->start();
    }
    return e.value;
}

void Animator::forget(const QObject* obj)
{
    m_watched.remove(obj);
    for (auto it = m_entries.begin(); it != m_entries.end();) {
        if (it.key().first == obj) {
            if (it->anim) {
                it->anim->disconnect();
                it->anim->stop();
                it->anim->deleteLater();
            }
            it = m_entries.erase(it);
        }
        else {
            ++it;
        }
    }
}

} // namespace Lucent
