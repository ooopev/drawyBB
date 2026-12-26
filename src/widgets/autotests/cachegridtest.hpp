// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>

class CacheGridTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void invalidationDoesNotAllocateCells();
    void itemAlignedGridUsesOneCell();
    void evictionReusesUnreferencedPixmap();
};
