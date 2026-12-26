/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "serializejobtest.hpp"
#include "jobs/serializejob.hpp"
#include "context/applicationcontext.hpp"
#include "page/pagemanager.hpp"
#include "page/page.hpp"
#include "data-structures/quadtree.hpp"
#include "item/rectangle.hpp"
#include <QSignalSpy>
#include <QTest>
QTEST_MAIN(SerializeJobTest)

SerializeJobTest::SerializeJobTest(QObject *parent)
    : QObject{parent}
{
}

void SerializeJobTest::shouldHaveDefaultValues()
{
    const SerializeJob::SerializeInfo info;
    QCOMPARE(info.currentPage, 0);
    QVERIFY(info.pages.isEmpty());

    const SerializeJob j(nullptr);
    QVERIFY(j.canStart());
}

void SerializeJobTest::incrementalMatchesSynchronous()
{
    QWidget window;
    ApplicationContext context(&window);
    Page *page = context.pageManager()->currentPageObject();
    auto item = std::make_shared<RectangleItem>();
    item->setStart(QPointF(10, 20));
    item->setEnd(QPointF(60, 80));
    page->quadtree().insertItem(item);

    SerializeJob::SerializeInfo info{.currentPage = 0, .pages = {page}};
    auto *synchronous = new SerializeJob(&context);
    synchronous->setSerializeInfo(info);
    QSignalSpy expected(synchronous, &SerializeJob::serializeDone);
    synchronous->start();
    QCOMPARE(expected.size(), 1);

    auto *incremental = new SerializeJob(&context);
    incremental->setSerializeInfo(info);
    QSignalSpy actual(incremental, &SerializeJob::serializeDone);
    incremental->startIncremental();
    QTRY_COMPARE(actual.size(), 1);
    QCOMPARE(actual.takeFirst().at(0).toJsonObject(), expected.takeFirst().at(0).toJsonObject());
}

#include "moc_serializejobtest.cpp"
