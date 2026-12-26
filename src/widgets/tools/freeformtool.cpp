// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "freeformtool.hpp"
#include <KLocalizedString>

#include "canvas/canvas.hpp"
#include "command/commandhistory.hpp"
#include "command/insertitemcommand.hpp"
#include "common/renderitems.hpp"
#include "common/perftrace.hpp"
#include "drawy_perf_debug.h"
#include "context/applicationcontext.hpp"
#include "context/coordinatetransformer.hpp"
#include "context/renderingcontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "event/event.hpp"
#include "item/factory/freeformfactory.hpp"
#include "item/freeform.hpp"
#include "properties/widgets/propertymanager.hpp"
#include <utility>
using namespace Qt::Literals::StringLiterals;

FreeformTool::FreeformTool(ApplicationContext *context)
    : DrawingTool(context)
{
    m_itemFactory = std::make_unique<FreeformFactory>();

    m_cursor = QCursor{Qt::BlankCursor};
    m_properties = {Property::Type::StrokeWidth, Property::Type::StrokeColor, Property::Type::StrokeStyle, Property::Type::Opacity};
}

void FreeformTool::mousePressed(ApplicationContext *context)
{
    const UIContext *uiContext{context->uiContext()};

    if (uiContext->appEvent()->button() == Qt::LeftButton) {
        auto spatialContext{context->spatialContext()};
        auto renderingContext{context->renderingContext()};
        CoordinateTransformer &transformer{spatialContext->coordinateTransformer()};

        m_currentItem = std::dynamic_pointer_cast<FreeformItem>(m_itemFactory->create());

        m_currentItem->setProperty(Property::Type::StrokeWidth, uiContext->propertyManager()->value(Property::Type::StrokeWidth));
        m_currentItem->setProperty(Property::Type::StrokeColor, uiContext->propertyManager()->value(Property::Type::StrokeColor));
        m_currentItem->setProperty(Property::Type::Opacity, uiContext->propertyManager()->value(Property::Type::Opacity));
        m_currentItem->setProperty(Property::Type::StrokeStyle, uiContext->propertyManager()->value(Property::Type::StrokeStyle));

        m_lastPoint = uiContext->appEvent()->pos();
        m_lastBufferRect = {};
        m_itemList.clear();

        m_currentItem->addPoint(transformer.viewToWorld(m_lastPoint), uiContext->appEvent()->pressure());
        m_currentCache = QPixmap{renderingContext->canvas()->dimensions()};
        m_currentCache.fill(Qt::transparent);

        m_isDrawing = true;
    }
}

void FreeformTool::mouseMoved(ApplicationContext *context)
{
    if (m_isDrawing) {
        const bool trace = PerfTrace::enabled();
        const qint64 started = trace ? PerfTrace::nowNs() : 0;
        auto spatialContext{context->spatialContext()};
        auto renderingContext{context->renderingContext()};
        auto uiContext{context->uiContext()};
        CoordinateTransformer &transformer{spatialContext->coordinateTransformer()};

        const QPointF curPoint{uiContext->appEvent()->pos()};

        // distance between the two points in the "view" coordinate system
        // const double dist{std::sqrt(std::pow(m_lastPoint.x() - curPoint.x(), 2) + std::pow(m_lastPoint.y() - curPoint.y(), 2))};

        // if (dist < FreeformItem::minPointDistance()) {
        //     return;
        // }

        const qreal zoom{renderingContext->zoomFactor()};
        m_currentItem->addPoint(transformer.viewToWorld(curPoint), uiContext->appEvent()->pressure());
        const qint64 afterPoint = trace ? PerfTrace::nowNs() : 0;

        const QRectF worldBounds = m_currentItem->bufferBounds();
        const QRect bufferRect = QRectF((worldBounds.topLeft() - spatialContext->offsetPos()) * zoom,
                                        worldBounds.size() * zoom)
                                     .toAlignedRect()
                                     .adjusted(-2, -2, 2, 2);
        const QRect dirtyRect = (m_lastBufferRect | bufferRect).intersected(QRect(QPoint{}, renderingContext->canvas()->dimensions()));
        const qint64 afterBounds = trace ? PerfTrace::nowNs() : 0;
        const bool bufferFull = m_currentItem->isBufferFull();

        if (bufferFull) {
            QPainter cachePainter{&m_currentCache};
            cachePainter.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
            cachePainter.scale(zoom, zoom);
            m_currentItem->drawBuffer(cachePainter, spatialContext->offsetPos());
        }
        const qint64 afterCache = trace ? PerfTrace::nowNs() : 0;

        renderingContext->canvas()->paintOverlayRegion(dirtyRect, [&](QPainter &painter) {
            painter.drawPixmap(dirtyRect.topLeft(), m_currentCache, dirtyRect);
            if (!bufferFull) {
                painter.scale(zoom, zoom);
                m_currentItem->drawBuffer(painter, spatialContext->offsetPos());
            }
        });
        const qint64 afterOverlay = trace ? PerfTrace::nowNs() : 0;

        m_lastPoint = curPoint;
        m_lastBufferRect = bufferRect;
        renderingContext->markForUpdate(QRectF(dirtyRect.topLeft() / renderingContext->canvas()->scale(),
                                               QSizeF(dirtyRect.size()) / renderingContext->canvas()->scale())
                                            .toAlignedRect());
        if (trace) {
            const qint64 finished = PerfTrace::nowNs();
            if (finished - started >= PerfTrace::thresholdNs()) {
                qCWarning(DRAWY_PERF_LOG).nospace()
                    << "stage=freeform_move total_ms=" << PerfTrace::milliseconds(finished - started)
                    << " points_ms=" << PerfTrace::milliseconds(afterPoint - started)
                    << " bounds_ms=" << PerfTrace::milliseconds(afterBounds - afterPoint)
                    << " cache_ms=" << PerfTrace::milliseconds(afterCache - afterBounds)
                    << " overlay_ms=" << PerfTrace::milliseconds(afterOverlay - afterCache)
                    << " schedule_ms=" << PerfTrace::milliseconds(finished - afterOverlay)
                    << " dirty_pixels=" << qint64(dirtyRect.width()) * dirtyRect.height()
                    << " buffer_full=" << bufferFull << " zoom=" << zoom;
            }
        }
    }
}

void FreeformTool::mouseReleased(ApplicationContext *context)
{
    const UIContext *uiContext{context->uiContext()};

    if (uiContext->appEvent()->button() == Qt::LeftButton && m_isDrawing) {
        auto spatialContext{context->spatialContext()};
        auto renderingContext{context->renderingContext()};
        auto commandHistory{spatialContext->commandHistory()};

        m_currentItem->finalizeStroke();

        m_itemList.push_back(m_currentItem);
        commandHistory->push(std::make_shared<InsertItemCommand>(std::move(m_itemList)));

        m_currentItem.reset();
        m_currentCache = QPixmap{};
        m_lastBufferRect = {};

        m_isDrawing = false;
        renderingContext->markForRender();
        renderingContext->markForUpdate();

        QObject::connect(
            renderingContext,
            &RenderingContext::canvasUpdated,
            context,
            [renderingContext]() -> void {
                renderingContext->canvas()->setOverlayBg(Qt::transparent);
            },
            Qt::SingleShotConnection);
    }
}

void FreeformTool::tablet([[maybe_unused]] ApplicationContext *context)
{
    if (m_currentItem && m_currentItem->isPressureSimulated()) {
        m_currentItem->setSimulatePressure(false);
    }
}

void FreeformTool::cleanup()
{
    m_context->uiContext()->appEvent()->setButton(Qt::LeftButton);
    m_itemList.clear();
    mouseReleased(m_context);
}

Tool::Type FreeformTool::type() const
{
    return Tool::Type::Freeform;
}

QString FreeformTool::icon() const
{
    return u"draw-freehand"_s;
}
