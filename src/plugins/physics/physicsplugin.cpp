// SPDX-License-Identifier: GPL-3.0-or-later
#include "physicsplugin.hpp"
#include "physicsitem.hpp"
#include <KLocalizedString>
#include <KPluginFactory>
K_PLUGIN_CLASS_WITH_JSON(PhysicsPlugin, "physics_plugin.json")
using namespace Qt::Literals::StringLiterals;
namespace
{
class PhysicsFactory : public ItemFactory
{
public:
    explicit PhysicsFactory(PhysicsItem::Shape shape)
        : m_shape(shape)
    {
    }
    std::shared_ptr<Item> create() const override
    {
        return std::make_shared<PhysicsItem>(m_shape);
    }

private:
    PhysicsItem::Shape m_shape;
};
}
PhysicsPlugin::PhysicsPlugin(QObject *parent, const QVariantList &)
    : PluginForm(parent)
{
    // Keep the remaining shapes loadable from existing boards; show only the
    // symbols that take several strokes or curves to draw by hand.
    for (const auto shape : {PhysicsItem::Shape::Spring,
                             PhysicsItem::Shape::Pulley,
                             PhysicsItem::Shape::ConvexLens,
                             PhysicsItem::Shape::ConcaveLens,
                             PhysicsItem::Shape::Mirror,
                             PhysicsItem::Shape::Resistor}) {
        mPluginFormInfoList.append(PhysicsItem::info(shape));
    }
}
QString PhysicsPlugin::title() const
{
    return i18n("Physics shapes");
}
QString PhysicsPlugin::pluginName() const
{
    return u"physicsforms"_s;
}
std::unique_ptr<ItemFactory> PhysicsPlugin::generateItemFactory(const PluginFormInfo &info)
{
    for (int i = 0; i < PhysicsItem::count; ++i) {
        auto shape = static_cast<PhysicsItem::Shape>(i);
        if (info.name == PhysicsItem::name(shape))
            return std::make_unique<PhysicsFactory>(shape);
    }
    return {};
}
std::shared_ptr<Item> PhysicsPlugin::createItem(const QString &name)
{
    for (int i = 0; i < PhysicsItem::count; ++i) {
        auto shape = static_cast<PhysicsItem::Shape>(i);
        if (name == PhysicsItem::name(shape))
            return std::make_shared<PhysicsItem>(shape);
    }
    return {};
}
#include "physicsplugin.moc"
