// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "cachegridtest.hpp"
#include "data-structures/cachegrid.hpp"

#include <QTest>

QTEST_MAIN(CacheGridTest)

void CacheGridTest::invalidationDoesNotAllocateCells()
{
    CacheGrid grid(4, QSize(50, 50));
    grid.markDirty(QRect(0, 0, 1000, 1000));
    QCOMPARE(grid.size(), 0);

    const auto cell = grid.cell(QPoint(0, 0));
    QVERIFY(cell->dirty());
    cell->setDirty(false);

    grid.markDirty(QRect(300, 300, 10, 10));
    QVERIFY(!cell->dirty());
    grid.markDirty(QRect(1, 1, 10, 10));
    QVERIFY(cell->dirty());
    QCOMPARE(grid.size(), 1);
}

void CacheGridTest::itemAlignedGridUsesOneCell()
{
    const QRect itemBounds(137, 83, 300, 180);
    CacheGrid grid(4, itemBounds.size(), itemBounds.topLeft());
    grid.setBounds(itemBounds);

    const auto cells = grid.queryCells(itemBounds);
    QCOMPARE(cells.size(), 1);
    QCOMPARE(cells.front()->rect(), itemBounds);
    QCOMPARE(grid.queryCells(QRect(200, 100, 50, 50)).size(), 1);
}

void CacheGridTest::evictionReusesUnreferencedPixmap()
{
    CacheGrid grid(1, QSize(50, 50));
    auto first = grid.cell(QPoint(0, 0));
    auto *pixmap = &first->pixmap();
    first->setDirty(false);
    first.reset();

    auto second = grid.cell(QPoint(1, 0));
    QCOMPARE(second->point(), QPoint(1, 0));
    QCOMPARE(&second->pixmap(), pixmap);
    QVERIFY(second->dirty());

    auto third = grid.cell(QPoint(2, 0));
    QCOMPARE(second->point(), QPoint(1, 0));
    QVERIFY(&third->pixmap() != &second->pixmap());
}

#include "moc_cachegridtest.cpp"
