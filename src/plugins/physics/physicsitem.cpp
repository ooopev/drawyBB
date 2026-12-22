// SPDX-License-Identifier: GPL-3.0-or-later
// Circuit symbol geometry adapted from Marc Powell, Excalidraw Libraries (MIT).
#include "physicsitem.hpp"
#include "pluginform/pluginformutils.hpp"
#include "serializer/polygondeserializer.hpp"
#include "serializer/polygonserializer.hpp"
#include <KLocalizedString>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>

using namespace Qt::Literals::StringLiterals;
PhysicsItem::PhysicsItem(Shape shape)
    : m_shape(shape)
{
}

QString PhysicsItem::name(Shape shape)
{
    static const char *names[] =
        {"SPRING", "MASS", "PULLEY", "CONVEX_LENS", "CONCAVE_LENS", "MIRROR", "RAY", "RESISTOR", "BATTERY", "CAPACITOR", "GROUND", "LAMP"};
    return QString::fromLatin1(names[static_cast<int>(shape)]);
}
QString PhysicsItem::title(Shape shape)
{
    switch (shape) {
    case Shape::Spring:
        return i18n("Spring");
    case Shape::Mass:
        return i18n("Mass");
    case Shape::Pulley:
        return i18n("Pulley");
    case Shape::ConvexLens:
        return i18n("Convex lens");
    case Shape::ConcaveLens:
        return i18n("Concave lens");
    case Shape::Mirror:
        return i18n("Mirror");
    case Shape::Ray:
        return i18n("Light ray");
    case Shape::Resistor:
        return i18n("Resistor");
    case Shape::Battery:
        return i18n("Battery");
    case Shape::Capacitor:
        return i18n("Capacitor");
    case Shape::Ground:
        return i18n("Ground");
    case Shape::Lamp:
        return i18n("Lamp");
    }
    return {};
}
PluginForm::PluginFormInfo PhysicsItem::info(Shape shape)
{
    QList<Property::Type> properties{Property::Type::StrokeWidth, Property::Type::StrokeColor, Property::Type::StrokeStyle, Property::Type::Opacity};
    if (shape == Shape::Pulley || shape == Shape::ConvexLens || shape == Shape::ConcaveLens || shape == Shape::Mass || shape == Shape::Lamp) {
        properties.append(Property::Type::BackgroundStyle);
        properties.append(Property::Type::BackgroundColor);
    }
    return {.pluginName = u"physicsforms"_s, .toolTip = title(shape), .name = name(shape), .iconName = u"draw-line"_s, .properties = properties};
}
QPainterPath PhysicsItem::path() const
{
    const QRectF box = QRectF(start(), end()).normalized();
    const qreal x = box.left(), y = box.top(), w = box.width(), h = box.height();
    auto pt = [=](qreal u, qreal v) {
        return QPointF(x + u * w, y + v * h);
    };
    QPainterPath p;
    switch (m_shape) {
    case Shape::Spring:
        p.moveTo(pt(0, .5));
        p.lineTo(pt(.1, .5));
        for (int i = 0; i < 8; ++i)
            p.lineTo(pt(.15 + i * .1, i % 2 ? .75 : .25));
        p.lineTo(pt(.9, .5));
        p.lineTo(pt(1, .5));
        break;
    case Shape::Mass:
        p.addRect(box);
        break;
    case Shape::Pulley:
        p.addEllipse(box);
        p.moveTo(pt(.5, .5));
        p.lineTo(pt(.5, 0));
        break;
    case Shape::ConvexLens:
        p.moveTo(pt(.5, 0));
        p.quadTo(pt(.92, .5), pt(.5, 1));
        p.quadTo(pt(.08, .5), pt(.5, 0));
        break;
    case Shape::ConcaveLens:
        p.moveTo(pt(.25, 0));
        p.quadTo(pt(.53, .5), pt(.25, 1));
        p.lineTo(pt(.75, 1));
        p.quadTo(pt(.47, .5), pt(.75, 0));
        p.closeSubpath();
        break;
    case Shape::Mirror:
        p.moveTo(pt(.15, 0));
        p.lineTo(pt(.15, 1));
        for (int i = 0; i < 6; ++i) {
            const qreal v = i / 6.0;
            p.moveTo(pt(.15, v));
            p.lineTo(pt(.45, v + .12));
        }
        break;
    case Shape::Ray:
        p.moveTo(pt(0, .5));
        p.lineTo(pt(1, .5));
        p.moveTo(pt(.8, .3));
        p.lineTo(pt(1, .5));
        p.lineTo(pt(.8, .7));
        break;
    case Shape::Capacitor: // Marc Powell, Excalidraw Circuit Components (MIT)
        p.moveTo(pt(0.000000, 0.553846));
        p.lineTo(pt(0.414013, 0.523078));
        p.moveTo(pt(0.433122, 0.030769));
        p.lineTo(pt(0.439491, 0.969231));
        p.moveTo(pt(0.528663, 0.000000));
        p.lineTo(pt(0.528663, 1.000000));
        p.moveTo(pt(0.535032, 0.538461));
        p.lineTo(pt(1.000000, 0.523078));
        break;
    case Shape::Ground: // Marc Powell, Excalidraw Circuit Components (MIT)
        p.moveTo(pt(0.490910, 0.000000));
        p.lineTo(pt(0.472729, 0.682927));
        p.moveTo(pt(0.000000, 0.682927));
        p.lineTo(pt(1.000000, 0.666666));
        p.moveTo(pt(0.281818, 0.837398));
        p.lineTo(pt(0.718184, 0.853659));
        p.moveTo(pt(0.472729, 1.000000));
        p.lineTo(pt(0.581820, 1.000000));
        break;
    case Shape::Battery: // Marc Powell, Excalidraw Circuit Components (MIT)
        p.moveTo(pt(0.000000, 0.471585));
        p.lineTo(pt(1.000000, 0.460576));
        p.moveTo(pt(0.235294, 0.614698));
        p.lineTo(pt(0.784313, 0.581672));
        p.moveTo(pt(0.529412, 0.449568));
        p.lineTo(pt(0.499941, 0.000000));
        p.moveTo(pt(0.509803, 0.592680));
        p.lineTo(pt(0.470588, 1.000000));
        break;
    case Shape::Resistor: // Marc Powell, Excalidraw Circuit Components (MIT)
        p.moveTo(pt(1.000000, 0.657143));
        p.lineTo(pt(0.832580, 0.628571));
        p.lineTo(pt(0.746606, 0.000000));
        p.lineTo(pt(0.656109, 0.971428));
        p.lineTo(pt(0.533937, 0.057143));
        p.lineTo(pt(0.466064, 1.000000));
        p.lineTo(pt(0.343892, 0.114285));
        p.lineTo(pt(0.303167, 0.714285));
        p.lineTo(pt(0.000000, 0.685714));
        break;
    case Shape::Lamp:
        p.addEllipse(box);
        p.moveTo(pt(.2, .2));
        p.lineTo(pt(.8, .8));
        p.moveTo(pt(.8, .2));
        p.lineTo(pt(.2, .8));
        break;
    }
    return p;
}
void PhysicsItem::drawItem(QPainter &painter, const QPointF &offset) const
{
    painter.save();
    painter.translate(-offset);
    if (m_shape == Shape::Pulley || m_shape == Shape::ConvexLens || m_shape == Shape::ConcaveLens || m_shape == Shape::Mass || m_shape == Shape::Lamp) {
        prepareBackground(painter);
    } else {
        painter.setBrush(Qt::NoBrush);
    }
    painter.drawPath(path());
    painter.restore();
}
bool PhysicsItem::intersects(const QRectF &rect)
{
    const QPainterPath transformed = transformObj().map(path());
    if (isFilled() && transformed.intersects(rect)) {
        return true;
    }
    QPainterPathStroker stroker;
    stroker.setWidth(qMax(4, property(Property::Type::StrokeWidth).value<int>()));
    return stroker.createStroke(transformed).intersects(rect);
}
QJsonObject PhysicsItem::serialize(int zorder) const
{
    QJsonObject obj = PolygonSerializer(this).serialize(zorder);
    PluginFormUtils::serializePluginForm(obj, u"physicsforms"_s, name(m_shape));
    return obj;
}
void PhysicsItem::deserialize(const QJsonObject &obj)
{
    PolygonDeserializer(this).deserialize(obj);
}
