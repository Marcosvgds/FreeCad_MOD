// SPDX-License-Identifier: LGPL-2.1-or-later
// Qt style plugin entry point: makes the style available as
// QStyleFactory::create("Lucent").
#include <QStylePlugin>

#include "LucentStyle.h"

class LucentStylePlugin : public QStylePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QStyleFactoryInterface_iid FILE "lucent.json")
public:
    QStyle* create(const QString& key) override
    {
        if (key.compare(QLatin1String("lucent"), Qt::CaseInsensitive) == 0)
            return new Lucent::LucentStyle();
        return nullptr;
    }
};

#include "LucentPlugin.moc"
