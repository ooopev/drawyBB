// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
// SPDX-FileCopyrightText: 2020 Excalidraw
// SPDX-FileCopyrightText: 2020 Preet Shihn
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "line.hpp"

#include "common/utils/math.hpp"
#include "item/itemutils.hpp"
#include "serializer/linedeserializer.hpp"
#include "serializer/lineserializer.hpp"
#include <QJsonObject>
#include <QJsonArray>
#include <QPainterPath>
#include <QPainterPathStroker>

LineItem::LineItem()
{
    m_properties[Property::Type::StrokeWidth] = Property{1, Property::Type::StrokeWidth};
    m_properties[Property::Type::StrokeColor] = Property{QColor(Qt::black), Property::Type::StrokeColor};
    m_properties[Property::Type::Opacity] = Property{255, Property::Type::Opacity};
    m_properties[Property::Type::StrokeStyle] = Property{ItemUtils::convertItemStrokeTypeEnumToString(Item::StrokeType::Solid), Property::Type::StrokeStyle};
}

void LineItem::draw(QPainter &painter, const QPointF &offset)
{
    QPen pen;

    QColor color{property(Property::Type::StrokeColor).value<QColor>()};
    color.setAlpha(property(Property::Type::Opacity).value<int>());
    pen.setStyle(ItemUtils::convertItemStrokeTypeStringToPenStyle(property(Property::Type::StrokeStyle).value<QString>()));

    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setWidth(property(Property::Type::StrokeWidth).value<int>());
    pen.setColor(color);

    painter.setPen(pen);

    drawItem(painter, offset);
}

QPainterPath LineItem::curvePath() const
{
    QPainterPath path;
    if (m_points.size() < 2) {
        path.moveTo(start());
        path.lineTo(end());
        return path;
    }
    path.moveTo(m_points.first());
    if (m_points.size() == 2 || !m_smooth) {
        for (int i = 1; i < m_points.size(); ++i) path.lineTo(m_points[i]);
        return path;
    }
    // Port of Excalidraw packages/math/src/curveToBezier.ts (MIT),
    // itself ported from points-on-curve by Preet Shihn. Keep the
    // three-point control-point case: it is different from interpolation.
    if (m_points.size() == 3) {
        path.cubicTo(m_points[1], m_points[2], m_points[2]);
        return path;
    }
    for (int i = 0; i < m_points.size() - 1; ++i) {
        const QPointF previous = i == 0 ? m_points[0] : m_points[i - 1];
        const QPointF current = m_points[i];
        const QPointF next = m_points[i + 1];
        const QPointF following = i + 2 < m_points.size() ? m_points[i + 2] : m_points.last();
        path.cubicTo(current + (next - previous) / 6.0,
                     next + (current - following) / 6.0,
                     next);
    }
    return path;
}

void LineItem::drawItem(QPainter &painter, const QPointF &offset) const
{
    painter.save();
    painter.translate(-offset);
    if (m_points.size() < 3) {
        painter.drawLine(start(), end());
    } else {
        painter.drawPath(curvePath());
    }
    painter.restore();
}

// Copied from Krita, with modifications
static QPointF straightLine(QPointF lineVector)
{
    qreal lineAngle = std::atan2(lineVector.y(), lineVector.x());

    if (lineAngle < 0) {
        lineAngle += 2 * M_PI;
    }

    const qreal ANGLE_BETWEEN_CONSTRAINED_LINES = (2 * M_PI) / 24;

    const quint32 constrainedLineIndex = qFloor((lineAngle / ANGLE_BETWEEN_CONSTRAINED_LINES) + 0.5);
    const qreal constrainedLineAngle = constrainedLineIndex * ANGLE_BETWEEN_CONSTRAINED_LINES;

    const qreal lineLength = std::sqrt((lineVector.x() * lineVector.x()) + (lineVector.y() * lineVector.y()));

    const QPointF constrainedLineVector(lineLength * std::cos(constrainedLineAngle), lineLength * std::sin(constrainedLineAngle));

    return constrainedLineVector;
}

void LineItem::initPoints(QPointF start)
{
    m_start = start;
    m_end = start;
    m_boundingBox = QRectF{start, start};
    if (formType() == Item::FormType::Line) m_points = {start, start, start};
}

void LineItem::setStart(QPointF start)
{
    m_start = start;
    if (!m_points.isEmpty()) {
        m_points[0] = start;
        if (m_autoMidpoint && m_points.size() == 3) m_points[1] = (m_points[0] + m_points[2]) / 2;
    }
    updateBoundingBox();
}

void LineItem::setEnd(QPointF end)
{
    m_end = end;
    if (!m_points.isEmpty()) {
        m_points.last() = end;
        if (m_autoMidpoint && m_points.size() == 3) m_points[1] = (m_points[0] + m_points[2]) / 2;
    }
    updateBoundingBox();
}

const QPointF &LineItem::start() const
{
    return m_start;
}

const QPointF &LineItem::end() const
{
    return m_end;
}

void LineItem::updateBoundingBox()
{
    const int width = property(Property::Type::StrokeWidth).value<int>();
    m_boundingBox = curvePath().boundingRect();
    // Include control points: the three-point Bézier does not necessarily pass
    // through its handles, but they must remain inside the selectable bounds.
    for (const QPointF &point : m_points) {
        m_boundingBox = m_boundingBox.united(QRectF(point, QSizeF(0.001, 0.001)));
    }
    m_boundingBox.adjust(-width, -width, width, width);
}

void LineItem::commitTransformation()
{
    const auto [scaleX, scaleY]{Common::Utils::Math::extractScale(m_transform)};
    const QTransform filtered{scaleX, 0, 0, scaleY, 0, 0};

    m_start = filtered.map(m_start);
    m_end = filtered.map(m_end);
    for (QPointF &point : m_points) point = filtered.map(point);

    setDirty(true);
    updateBoundingBox();
}

void LineItem::setEndWithShift(QPointF end)
{
    setEnd(start() + straightLine(end - start()));
}

bool LineItem::intersects(const QRectF &rect)
{
    // Stroking the curve is expensive, reject on the bounding box first
    if (!boundingBox().intersects(rect)) {
        return false;
    }

    QPainterPathStroker stroker;
    stroker.setWidth(qMax(4, property(Property::Type::StrokeWidth).value<int>()));
    return m_transform.map(stroker.createStroke(curvePath())).intersects(rect);
}

Item::FormType LineItem::formType() const
{
    return Item::FormType::Line;
}

QJsonObject LineItem::serialize(int zorder) const
{
    const LineSerializer serialize(this);
    QJsonObject obj = serialize.serialize(zorder);
    if (formType() == Item::FormType::Line && m_points.size() >= 2) {
        QJsonArray points;
        for (const QPointF &point : m_points) {
            QJsonArray pair; pair.append(point.x()); pair.append(point.y()); points.append(pair);
        }
        obj[QStringLiteral("points")] = points;
        obj[QStringLiteral("smooth")] = m_smooth;
    }
    return obj;
}

void LineItem::deserialize(const QJsonObject &obj)
{
    LineDeserializer deserializer(this);
    deserializer.deserialize(obj);
    if (formType() == Item::FormType::Line) {
        QVector<QPointF> points;
        for (const QJsonValue &value : obj.value(QStringLiteral("points")).toArray()) {
            const QJsonArray pair = value.toArray();
            if (pair.size() == 2) points.append(QPointF(pair[0].toDouble(), pair[1].toDouble()));
        }
        m_smooth = obj.value(QStringLiteral("smooth")).toBool(false);
        if (points.size() >= 2) setPoints(points);
        else setPoints({start(), end()});
    }
}

QList<TransformHandlerUtils::Type> LineItem::transformHandlers() const
{
    using enum TransformHandlerUtils::Type;
    return {LineResizeTransformHandler, LineMoveTransformHandler};
}

void LineItem::setPoints(const QVector<QPointF> &points)
{
    if (points.size() < 2) return;
    m_points = points; m_start = points.first(); m_end = points.last(); m_autoMidpoint = false; updateBoundingBox();
}
void LineItem::setPoint(int index, QPointF point)
{
    if (index < 0 || index >= m_points.size()) return;
    m_points[index] = point; m_start = m_points.first(); m_end = m_points.last();
    m_autoMidpoint = false; updateBoundingBox();
}
void LineItem::insertPoint(int index, QPointF point)
{
    if (index < 1 || index >= m_points.size()) return;
    m_points.insert(index, point); m_autoMidpoint = false; updateBoundingBox();
}
void LineItem::removePoint(int index)
{
    if (index < 1 || index >= m_points.size()-1 || m_points.size() <= 2) return;
    m_points.removeAt(index); updateBoundingBox();
}

void LineItem::setSmooth(bool smooth)
{
    m_smooth = smooth;
    updateBoundingBox();
}
