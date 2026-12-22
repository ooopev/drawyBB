// SPDX-FileCopyrightText: 2026 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QPointF>

#include "itemcommand.hpp"
#include <QObject>

class ApplicationContext;

class LineResizeItemCommand : public ItemCommand
{
    Q_GADGET
public:
    enum class HandleType : int8_t {
        Start,
        End,
        Point,
        Insert
    };

    Q_ENUM(HandleType)

    LineResizeItemCommand(QList<std::shared_ptr<Item>> items, const QPointF initialPos, const QPointF finalPos, const HandleType handleType, int pointIndex = -1);

    void redo(ApplicationContext *context) override;
    void undo(ApplicationContext *context) override;
    [[nodiscard]] QString text() const override;

private:
    QPointF m_initialPos{};
    QPointF m_finalPos{};

    HandleType m_handleType{};
    int m_pointIndex{-1};
};
