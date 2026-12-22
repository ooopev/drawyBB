// SPDX-License-Identifier: GPL-3.0-or-later
#include "lasertool.hpp"
#include "canvas/canvas.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "context/uicontext.hpp"
#include "event/event.hpp"
#include <QDateTime>
#include <QLineF>
#include <QPainter>
#include <algorithm>

LaserTool::LaserTool(ApplicationContext *context)
    : Tool(context)
{
    m_cursor = QCursor(Qt::CrossCursor);
    m_timer.setInterval(30);
    if (context) {
        QObject::connect(&m_timer, &QTimer::timeout, context, [this]() { redraw(); });
    }
}

void LaserTool::mousePressed(ApplicationContext *context)
{
    if (context->uiContext()->appEvent()->button() != Qt::LeftButton) {
        return;
    }
    m_points.clear();
    m_drawing = true;
    m_points.append({context->uiContext()->appEvent()->pos(), QDateTime::currentMSecsSinceEpoch()});
    m_timer.start();
    redraw();
}

void LaserTool::mouseMoved(ApplicationContext *context)
{
    if (!m_drawing) {
        return;
    }
    const QPointF point = context->uiContext()->appEvent()->pos();
    if (!m_points.isEmpty() && QLineF(point, m_points.last().point).length() < 2) {
        return;
    }
    m_points.append({point, QDateTime::currentMSecsSinceEpoch()});
    if (m_points.size() > 256) {
        m_points.removeFirst();
    }
}

void LaserTool::mouseReleased(ApplicationContext *context)
{
    if (context->uiContext()->appEvent()->button() == Qt::LeftButton) {
        m_drawing = false;
    }
}

void LaserTool::leave([[maybe_unused]] ApplicationContext *context)
{
    m_drawing = false;
}

void LaserTool::cleanup()
{
    m_timer.stop();
    m_points.clear();
    m_drawing = false;
    if (m_context) {
        auto *rendering = m_context->renderingContext();
        rendering->canvas()->setOverlayBg(Qt::transparent);
        rendering->markForUpdate();
    }
}

void LaserTool::redraw()
{
    if (!m_context) {
        return;
    }
    auto *rendering = m_context->renderingContext();
    auto *canvas = rendering->canvas();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    constexpr qint64 lifetime = 850;
    if (m_drawing && !m_points.isEmpty()) {
        m_points.last().time = now;
    }
    while (!m_points.isEmpty() && now - m_points.first().time > lifetime) {
        m_points.removeFirst();
    }

    canvas->setOverlayBg(Qt::transparent);
    if (m_points.isEmpty()) {
        m_timer.stop();
        rendering->markForUpdate();
        return;
    }

    canvas->paintOverlay([&](QPainter &painter) {
        painter.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < m_points.size(); ++i) {
            const qreal fade = std::clamp(1.0 - (now - m_points[i].time) / qreal(lifetime), 0.0, 1.0);
            const QColor red(255, 35, 55, qRound(255 * fade));
            painter.setPen(QPen(red, 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (i == 0) {
                painter.drawPoint(m_points[i].point);
            } else {
                painter.drawLine(m_points[i - 1].point, m_points[i].point);
            }
        }
    });
    rendering->markForUpdate();
}

Tool::Type LaserTool::type() const
{
    return Type::Laser;
}

QString LaserTool::icon() const
{
    return QStringLiteral("laser-pointer.svg");
}

bool LaserTool::useCustomIcon() const
{
    return true;
}
