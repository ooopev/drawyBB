// SPDX-License-Identifier: GPL-3.0-or-later
#include "loadjobtest.hpp"
#include "common/utils/compression.hpp"
#include "jobs/loadjob.hpp"
#include "serializer/serializerutils.hpp"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

QTEST_MAIN(LoadJobTest)

void LoadJobTest::corruptFileFailsWithoutCrash()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("broken.drawy"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("not a zstd frame"), 16);
    file.close();

    auto *job = new LoadJob(nullptr);
    job->setFileName(path);
    QSignalSpy failure(job, &LoadJob::loadFailed);
    job->start();
    QCOMPARE(failure.size(), 1);
}

void LoadJobTest::saveReplacesCompleteFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("board.drawy"));
    SerializerUtils::saveInFile(QJsonObject{{QStringLiteral("generation"), 1}}, path);
    SerializerUtils::saveInFile(QJsonObject{{QStringLiteral("generation"), 2}}, path);

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray data = Common::Utils::Compression::decompressData(file.readAll());
    QCOMPARE(QJsonDocument::fromJson(data).object().value(QStringLiteral("generation")).toInt(), 2);
}

#include "moc_loadjobtest.cpp"
