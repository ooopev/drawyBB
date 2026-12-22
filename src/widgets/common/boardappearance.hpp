// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QCoreApplication>

namespace BoardAppearance
{
inline QColor accent()
{
    const auto *app = QCoreApplication::instance();
    const QColor color = app ? app->property("drawyBoardAccent").value<QColor>() : QColor{};
    return color.isValid() ? color : QColor("#c8b89d");
}
}
