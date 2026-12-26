// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "quadtreetest.hpp"
#include "data-structures/quadtree.hpp"
#include "item/rectangle.hpp"

#include <QTest>

QTEST_MAIN(QuadTreeTest)

void QuadTreeTest::shouldIndexObjectsOnceAcrossQuadrants()
{
    QuadTree tree(QRectF(0, 0, 100, 100), 1);
    const auto makeItem = [](const QRectF &rect) {
        auto item = std::make_shared<RectangleItem>();
        item->setStart(rect.topLeft());
        item->setEnd(rect.bottomRight());
        return item;
    };

    auto first = makeItem(QRectF(10, 10, 10, 10));
    auto second = makeItem(QRectF(70, 70, 10, 10));
    auto crossing = makeItem(QRectF(45, 45, 10, 10));
    tree.insertItem(first);
    tree.insertItem(second);
    tree.insertItem(crossing);

    const auto all = tree.getAllItems();
    QCOMPARE(all.size(), 3);
    const auto query = [](const std::shared_ptr<Item> &, const QRectF &) { return true; };
    QCOMPARE(tree.queryItems(QRectF(0, 0, 100, 100), query).size(), 3);
    QCOMPARE(tree.queryItems(QRectF(46, 46, 2, 2), query).size(), 1);

    tree.deleteItem(second, false);
    second->translate(QPointF(-50, -50));
    tree.insertItem(second, false);
    QCOMPARE(tree.queryItems(QRectF(22, 22, 2, 2), query).size(), 1);
    QCOMPARE(tree.queryItems(QRectF(70, 70, 10, 10), query).size(), 0);
    QCOMPARE(tree.getAllItems().size(), 3);
}

#include "moc_quadtreetest.cpp"
