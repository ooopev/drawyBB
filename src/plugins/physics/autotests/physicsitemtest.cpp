// SPDX-License-Identifier: GPL-3.0-or-later
#include "physicsitemtest.hpp"
#include "physicsitem.hpp"
#include "item/itemutils.hpp"
#include <QImage>
#include <QPainter>
#include <QTest>

QTEST_MAIN(PhysicsItemTest)

void PhysicsItemTest::colorsAndSelection()
{
    PhysicsItem lens(PhysicsItem::Shape::ConvexLens);
    lens.initPoints(QPointF(0, 0));
    lens.setEnd(QPointF(100, 100));
    lens.setProperty(Property::Type::StrokeWidth, Property{2, Property::Type::StrokeWidth});
    lens.setProperty(Property::Type::StrokeColor, Property{QColor(Qt::red), Property::Type::StrokeColor});
    lens.setProperty(Property::Type::BackgroundStyle,
                     Property{ItemUtils::convertItemBackgroundTypeEnumToString(Item::BackgroundType::Solid), Property::Type::BackgroundStyle});
    lens.setProperty(Property::Type::BackgroundColor, Property{QColor(Qt::blue), Property::Type::BackgroundColor});

    QImage target(120, 120, QImage::Format_ARGB32_Premultiplied);
    target.fill(Qt::transparent);
    QPainter painter(&target);
    lens.draw(painter, {});
    painter.end();
    QVERIFY(target.pixelColor(50, 50).blue() > 200);
    QVERIFY(target.pixelColor(50, 1).red() > 150);
    QVERIFY(lens.intersects(QRectF(45, 45, 10, 10)));

    PhysicsItem spring(PhysicsItem::Shape::Spring);
    spring.initPoints(QPointF(0, 0));
    spring.setEnd(QPointF(100, 100));
    QVERIFY(spring.intersects(QRectF(30, 20, 10, 10)));
    QVERIFY(!spring.intersects(QRectF(0, 80, 5, 5)));
}

#include "moc_physicsitemtest.cpp"
