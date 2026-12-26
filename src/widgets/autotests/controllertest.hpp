// SPDX-FileCopyrightText: 2026 Codex <codex@localhost>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>

class ControllerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void handToolStartsDragAfterRecentClick();
};
