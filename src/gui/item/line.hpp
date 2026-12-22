// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include "libdrawygui_export.h"

#include "polygon.hpp"
#include <QPainterPath>

class LIBDRAWYGUI_EXPORT LineItem : public Item
{
public:
    LineItem();
    ~LineItem() override = default;

    virtual void initPoints(QPointF start);
    virtual void setStart(QPointF start);
    virtual void setEnd(QPointF end);

    void setEndWithShift(QPointF end);
    void setSmooth(bool smooth);
    [[nodiscard]] bool isSmooth() const { return m_smooth; }
    [[nodiscard]] const QVector<QPointF> &points() const { return m_points; }
    void setPoint(int index, QPointF point);
    void insertPoint(int index, QPointF point);
    void removePoint(int index);
    void setPoints(const QVector<QPointF> &points);

    void draw(QPainter &painter, const QPointF &offset) override;

    void commitTransformation() override;

    [[nodiscard]] const QPointF &start() const;
    [[nodiscard]] const QPointF &end() const;

    [[nodiscard]] bool intersects(const QRectF &rect) override;

    [[nodiscard]] Item::FormType formType() const override;

    [[nodiscard]] QJsonObject serialize(int zorder) const override;
    void deserialize(const QJsonObject &obj) override;

    [[nodiscard]] QList<TransformHandlerUtils::Type> transformHandlers() const override;

    [[nodiscard]] bool operator==(const LineItem &other) const = default;

protected:
    void drawItem(QPainter &painter, const QPointF &offset) const override;

private:
    LIBDRAWYGUI_NO_EXPORT void updateBoundingBox();
    [[nodiscard]] QPainterPath curvePath() const;
    QPointF m_start{};
    QPointF m_end{};
    QVector<QPointF> m_points;
    bool m_autoMidpoint{true};
    bool m_smooth{true};
};
