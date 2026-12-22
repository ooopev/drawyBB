// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "item/polygon.hpp"
#include "libphysicsforms_export.h"
#include "pluginform/pluginform.hpp"

class LIBPHYSICSFORMS_EXPORT PhysicsItem : public PolygonItem
{
public:
    enum class Shape {
        Spring,
        Mass,
        Pulley,
        ConvexLens,
        ConcaveLens,
        Mirror,
        Ray,
        Resistor,
        Battery,
        Capacitor,
        Ground,
        Lamp
    };
    explicit PhysicsItem(Shape shape);
    Shape shape() const
    {
        return m_shape;
    }
    void drawItem(QPainter &painter, const QPointF &offset) const override;
    bool intersects(const QRectF &rect) override;
    Item::FormType formType() const override
    {
        return Item::FormType::Custom;
    }
    QJsonObject serialize(int zorder) const override;
    void deserialize(const QJsonObject &obj) override;
    static PluginForm::PluginFormInfo info(Shape shape);
    static QString name(Shape shape);
    static QString title(Shape shape);
    static constexpr int count = 12;

private:
    QPainterPath path() const;
    Shape m_shape;
};
