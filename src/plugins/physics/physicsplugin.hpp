// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pluginform/pluginform.hpp"
class PhysicsPlugin : public PluginForm
{
    Q_OBJECT
public:
    explicit PhysicsPlugin(QObject *parent = nullptr, const QVariantList & = {});
    int order() const override
    {
        return 20;
    }
    QString title() const override;
    QString pluginName() const override;
    std::unique_ptr<ItemFactory> generateItemFactory(const PluginFormInfo &info) override;
    std::shared_ptr<Item> createItem(const QString &name) override;
};
