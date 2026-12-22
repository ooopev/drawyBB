/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "serializerutils.hpp"
#include "common/utils/compression.hpp"
#include "drawy_gui_debug.h"
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointF>
using namespace Qt::Literals::StringLiterals;
int SerializerUtils::version()
{
    return static_cast<int>(Version::HtmlText);
}

int SerializerUtils::pageVersion()
{
    return static_cast<int>(Version::Page);
}

QJsonObject SerializerUtils::toJson(const QPointF &point)
{
    QJsonObject result;
    result[u"x"_s] = QJsonValue(point.x());
    result[u"y"_s] = QJsonValue(point.y());

    return result;
}

QByteArray SerializerUtils::compressData(const QJsonObject &obj)
{
    const QJsonDocument doc{obj};
    const auto data{doc.toJson(QJsonDocument::Compact)};
    const auto compressedData{Common::Utils::Compression::compressData(data)};
    return compressedData;
}

void SerializerUtils::saveInFile(const QJsonObject &obj, const QString &fileName)
{
    const QByteArray compressedData = SerializerUtils::compressData(obj);
    QSaveFile file{fileName};
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(DRAWY_GUI_LOG) << "Could not open save file:" << fileName << file.errorString();
        return;
    }
    const qint64 written = file.write(compressedData);
    if (written != compressedData.size() || !file.commit()) {
        qCWarning(DRAWY_GUI_LOG) << "Could not finish saving:" << fileName << file.errorString();
        file.cancelWriting();
        return;
    }

    qCDebug(DRAWY_GUI_LOG) << "Saved to file: " << fileName;
}
