/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "serializejob.hpp"
#include "data-structures/quadtree.hpp"
#include "drawy_debug.h"
#include "page/page.hpp"
#include "serializer/serializerutils.hpp"
#include "common/perftrace.hpp"
#include "drawy_perf_debug.h"
#include <QDebug>
#include <QJsonArray>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QTimer>
using namespace Qt::Literals::StringLiterals;
SerializeJob::SerializeJob(ApplicationContext *context, QObject *parent)
    : QObject{parent}
    , mApplicationContext(context)
{
}

SerializeJob::~SerializeJob() = default;

bool SerializeJob::canStart() const
{
    // If in the future we need to check it.
    // For the moment return true
    return true;
}

void SerializeJob::start()
{
    if (!canStart()) {
        qCWarning(DRAWY_LOG) << "It's not valid";
        Q_EMIT serializeDone({});
        deleteLater();
        return;
    }
    serializeItems();
}

void SerializeJob::startIncremental()
{
    if (!canStart()) {
        Q_EMIT serializeDone({});
        deleteLater();
        return;
    }

    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    // Keep the item list and z-order stable while serializing in short batches.
    m_snapshots.reserve(mSerializeInfo.pages.size());
    for (const Page *page : std::as_const(mSerializeInfo.pages)) {
        PageSnapshot snapshot;
        snapshot.metadata[u"offset_pos"_s] = SerializerUtils::toJson(page->offsetPos());
        snapshot.metadata[u"zoom_factor"_s] = page->zoomFactor();
        snapshot.metadata[u"page_name"_s] = page->name();
        snapshot.items = page->quadtree().getAllItems();
        snapshot.zorders.reserve(snapshot.items.size());
        for (const auto &item : std::as_const(snapshot.items)) {
            snapshot.zorders.append(page->quadtree().zIndex(item));
        }
        m_snapshots.append(std::move(snapshot));
    }
    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=autosave_snapshot total_ms=" << PerfTrace::milliseconds(elapsed)
                << " pages=" << m_snapshots.size();
        }
    }
    QTimer::singleShot(0, this, &SerializeJob::serializeIncrementalBatch);
}

void SerializeJob::serializeIncrementalBatch()
{
    QElapsedTimer timer;
    timer.start();
    constexpr qint64 budgetNs = 2'000'000;
    qsizetype itemsSerialized = 0;

    while (m_pageIndex < m_snapshots.size()) {
        PageSnapshot &page = m_snapshots[m_pageIndex];
        while (m_itemIndex < page.items.size()) {
            m_incrementalItems.append(page.items[m_itemIndex]->serialize(page.zorders[m_itemIndex]));
            ++m_itemIndex;
            ++itemsSerialized;
            if (timer.nsecsElapsed() >= budgetNs) {
                if (PerfTrace::enabled() && timer.nsecsElapsed() >= PerfTrace::thresholdNs()) {
                    qCWarning(DRAWY_PERF_LOG).nospace()
                        << "stage=autosave_batch total_ms=" << PerfTrace::milliseconds(timer.nsecsElapsed())
                        << " items=" << itemsSerialized << " page=" << m_pageIndex;
                }
                QTimer::singleShot(1, this, &SerializeJob::serializeIncrementalBatch);
                return;
            }
        }
        page.metadata[u"items"_s] = m_incrementalItems;
        m_incrementalPages.append(page.metadata);
        page.items.clear();
        page.zorders.clear();
        m_incrementalItems = {};
        ++m_pageIndex;
        m_itemIndex = 0;
    }

    QJsonObject obj;
    obj[u"version"_s] = SerializerUtils::pageVersion();
    obj[u"current_page"_s] = mSerializeInfo.currentPage;
    obj[u"pages"_s] = m_incrementalPages;
    Q_EMIT serializeDone(obj);
    deleteLater();
}

void SerializeJob::serializeItems()
{
    QJsonObject obj;
    obj[u"version"_s] = SerializerUtils::pageVersion();
    obj[u"current_page"_s] = mSerializeInfo.currentPage;
    obj[u"pages"_s] = serializePages();
    Q_EMIT serializeDone(obj);
    deleteLater();
}

QJsonArray SerializeJob::serializePages() const
{
    QJsonArray pageArray;
    for (const auto *page : std::as_const(mSerializeInfo.pages)) {
        QJsonObject pageObj;
        pageObj[u"offset_pos"_s] = SerializerUtils::toJson(page->offsetPos());
        pageObj[u"zoom_factor"_s] = page->zoomFactor();
        pageObj[u"page_name"_s] = page->name();

        QJsonArray array;
        const auto items = page->quadtree().getAllItems();
        for (const auto &item : items) {
            const int zorder = page->quadtree().zIndex(item);
            array.push_back(item->serialize(zorder));
        }
        pageObj[u"items"_s] = array;
        pageArray.append(pageObj);
    }
    return pageArray;
}

SerializeJob::SerializeInfo SerializeJob::serializeInfo() const
{
    return mSerializeInfo;
}

void SerializeJob::setSerializeInfo(const SerializeInfo &newSerializeInfo)
{
    mSerializeInfo = newSerializeInfo;
}

QDebug operator<<(QDebug d, const SerializeJob::SerializeInfo &t)
{
    d.space() << "currentPage:" << t.currentPage;
    d.space() << "Number of pages:" << t.pages.count();
    return d;
}

#include "moc_serializejob.cpp"
