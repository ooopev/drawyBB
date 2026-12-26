// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "itemcachetest.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "item/freeform.hpp"
#include "item/itemcache/itemcache.hpp"
#include "window/window.hpp"

#include <QPixmap>
#include <QTest>

QTEST_MAIN(ItemCacheTest)

namespace
{
class CountingFreeformItem : public FreeformItem
{
public:
    void draw(QPainter &painter, const QPointF &offset) override
    {
        ++drawCount;
        FreeformItem::draw(painter, offset);
    }

    int drawCount{0};
};
}

void ItemCacheTest::longStrokeIsRasterizedOnceAcrossViewportCells()
{
    MainWindow window({});
    auto *context = window.findChild<ApplicationContext *>();
    QVERIFY(context);

    auto item = std::make_shared<CountingFreeformItem>();
    for (int i = 0; i < 300; ++i) {
        item->addPoint(QPointF(450 + i, 470 + i % 20), 1.0);
    }
    item->finalizeStroke();

    auto &cache = context->renderingContext()->itemCache();
    for (int x : {0, 500}) {
        QPixmap tile(500, 500);
        tile.fill(Qt::transparent);
        QPainter painter(&tile);
        cache.drawCached(painter, item, QRectF(x, 0, 500, 500), QPointF(x, 0));
    }
    QCOMPARE(item->drawCount, 1);
}

#include "moc_itemcachetest.cpp"
