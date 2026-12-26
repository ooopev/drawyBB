/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "autosavejob.hpp"
#include "context/applicationcontext.hpp"
#include "drawy_autosave_debug.h"
#include "drawyglobalconfig.h"
#include "jobs/saveasjob.hpp"
#include "page/pagemanager.hpp"
#include "serializer/serializerutils.hpp"
#include "common/perftrace.hpp"
#include "drawy_perf_debug.h"
#include <QTimer>
#include <QJsonObject>
#include <exception>

AutoSaveJob::AutoSaveJob(ApplicationContext *context, QObject *parent)
    : QObject{parent}
    , mApplicationContext(context)
{
    m_savePool.setMaxThreadCount(1);
}

AutoSaveJob::~AutoSaveJob() = default;

void AutoSaveJob::start() const
{
    if (m_closing) return;
    constexpr int mseconds = 60 * 1000;
    QTimer::singleShot(DrawyGlobalConfig::self()->delay() * mseconds, this, &AutoSaveJob::saveFileIncremental);
}

void AutoSaveJob::saveFile()
{
    // Closing the window needs the newest snapshot on disk before it returns.
    m_closing = true;
    m_savePool.waitForDone();
    const QString fileName = DrawyGlobalConfig::self()->path();
    auto saveAsJob = new SaveAsJob(mApplicationContext, this);

    const SaveAsJob::SaveAsInfo info{
        .filePath = fileName,
        .pages = mApplicationContext->pageManager()->pages(),
        .currentPage = mApplicationContext->pageManager()->currentPage(),
        .isAutoSave = true,
    };

    saveAsJob->setSaveAsInfo(info);
    connect(saveAsJob, &SaveAsJob::saveFileDone, this, [fileName](const QJsonObject &obj) {
        SerializerUtils::saveInFile(obj, fileName);
        qCDebug(DRAWY_AUTOSAVE_LOG) << "Autosave file done: " << fileName;
    });

    saveAsJob->start();
}

void AutoSaveJob::saveFileIncremental()
{
    if (m_closing) return;

    const QString fileName = DrawyGlobalConfig::self()->path();
    auto *saveAsJob = new SaveAsJob(mApplicationContext, this);
    const SaveAsJob::SaveAsInfo info{
        .filePath = fileName,
        .pages = mApplicationContext->pageManager()->pages(),
        .currentPage = mApplicationContext->pageManager()->currentPage(),
        .isAutoSave = true,
    };
    saveAsJob->setSaveAsInfo(info);
    connect(saveAsJob, &SaveAsJob::saveFileDone, this, [this, fileName](const QJsonObject &obj) {
        if (m_closing) return;
        m_savePool.start([obj, fileName] {
            const bool trace = PerfTrace::enabled();
            const qint64 started = trace ? PerfTrace::nowNs() : 0;
            try {
                SerializerUtils::saveInFile(obj, fileName);
            } catch (const std::exception &error) {
                qCWarning(DRAWY_AUTOSAVE_LOG) << "Autosave failed:" << error.what();
            }
            if (trace) {
                const qint64 elapsed = PerfTrace::nowNs() - started;
                if (elapsed >= PerfTrace::thresholdNs()) {
                    qCWarning(DRAWY_PERF_LOG).nospace()
                        << "stage=autosave_write total_ms=" << PerfTrace::milliseconds(elapsed)
                        << " thread=worker";
                }
            }
        });
        start();
    });
    saveAsJob->startIncremental();
}

#include "moc_autosavejob.cpp"
