// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>

class LoadJobTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void corruptFileFailsWithoutCrash();
    void saveReplacesCompleteFile();
};
