// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "renderingcontext.hpp"

#include <QPoint>
#include <QScreen>
#include <chrono>

#include "applicationcontext.hpp"
#include "canvas/canvas.hpp"
#include "common/constants.hpp"
#include "common/perftrace.hpp"
#include "common/renderitems.hpp"
#include "coordinatetransformer.hpp"
#include "data-structures/cachegrid.hpp"
#include "item/itemcache/itemcache.hpp"
#include "page/page.hpp"
#include "page/pagemanager.hpp"
#include "spatialcontext.hpp"

#include "drawy_debug.h"
#include "drawy_perf_debug.h"

RenderingContext::RenderingContext(ApplicationContext *context)
    : QObject{context}
    , m_applicationContext(context)
{
    m_canvas = new Canvas(m_applicationContext->parentWidget());
    m_frameTimer.setTimerType(Qt::PreciseTimer);
    m_cacheGrid = std::make_unique<CacheGrid>(100, QSize{500, 500});
    m_itemCache = std::make_unique<ItemCache>(m_applicationContext);
    canvasResized();

    connect(m_canvas, &Canvas::resizeEventCalled, this, &RenderingContext::canvasResized);
    connect(&m_frameTimer, &QChronoTimer::timeout, m_canvas, [&]() {
        const bool trace = PerfTrace::enabled();
        const qint64 started = trace ? PerfTrace::nowNs() : 0;
        const qint64 waitNs = trace && m_pendingSinceNs ? started - m_pendingSinceNs : 0;
        const qint64 tickGapNs = trace && m_lastFrameTickNs ? started - m_lastFrameTickNs : 0;
        m_pendingSinceNs = 0;
        m_lastFrameTickNs = started;
        const bool rendered = m_needsReRender;
        const bool updated = m_needsUpdate;
        if (m_needsReRender) {
            Common::renderCanvas(m_applicationContext);
            m_needsReRender = false;

            Q_EMIT canvasRendered();
        }
        const qint64 afterRender = trace ? PerfTrace::nowNs() : 0;

        if (m_needsUpdate) {
            if (m_updateRegion.width() == 0 || m_updateRegion.height() == 0) {
                m_canvas->update();
            } else {
                m_canvas->update(m_updateRegion);
            }

            m_updateRegion.setWidth(0);
            m_updateRegion.setHeight(0);
            m_needsUpdate = false;

            Q_EMIT canvasUpdated();
        }
        const qint64 finished = trace ? PerfTrace::nowNs() : 0;
        if (trace) {
            const qint64 intervalNs = 1'000'000'000 / qMax(1, fps());
            if (waitNs >= intervalNs + PerfTrace::thresholdNs()) {
                qCWarning(DRAWY_PERF_LOG).nospace()
                    << "stage=frame_wait wait_ms=" << PerfTrace::milliseconds(waitNs)
                    << " interval_ms=" << PerfTrace::milliseconds(intervalNs)
                    << " tick_gap_ms=" << PerfTrace::milliseconds(tickGapNs)
                    << " render_pending=" << rendered << " update_pending=" << updated;
            }
            if (finished - started >= PerfTrace::thresholdNs()) {
                qCWarning(DRAWY_PERF_LOG).nospace()
                    << "stage=frame_dispatch total_ms=" << PerfTrace::milliseconds(finished - started)
                    << " render_ms=" << PerfTrace::milliseconds(afterRender - started)
                    << " update_ms=" << PerfTrace::milliseconds(finished - afterRender);
            }
        }
        if (!m_needsReRender && !m_needsUpdate) {
            m_frameTimer.stop();
            m_lastFrameTickNs = 0;
        }
    });
}

RenderingContext::~RenderingContext()
{
    qCDebug(DRAWY_LOG) << "Object deleted: RenderingContext";
}

Canvas *RenderingContext::canvas() const
{
    return m_canvas;
}

void RenderingContext::setCanvasBackground(const QColor &color)
{
    m_canvas->setCanvasBg(color);
    m_hasComposedFrame = false;
    cacheGrid().markAllDirty();
    markForRender();
    markForUpdate();
}

CacheGrid &RenderingContext::cacheGrid() const
{
    return *m_cacheGrid;
}

ItemCache &RenderingContext::itemCache() const
{
    return *m_itemCache;
}

qreal RenderingContext::zoomFactor() const
{
    return m_applicationContext->pageManager()->currentPageObject()->zoomFactor();
}

void RenderingContext::zoomIn()
{
    updateZoomFactor(qMin(Common::zoomInLimit, zoomFactor() * Common::zoomMultiplier));
}

bool RenderingContext::canZoomIn() const
{
    return zoomFactor() < Common::zoomInLimit;
}

void RenderingContext::zoomOut()
{
    updateZoomFactor(qMax(Common::zoomOutLimit, zoomFactor() / Common::zoomMultiplier));
}

bool RenderingContext::canZoomOut() const
{
    return zoomFactor() > Common::zoomOutLimit;
}

void RenderingContext::updateZoomFactor(qreal newValue, QPoint center)
{
    const qreal oldZoomFactor = zoomFactor();
    const qreal newZoomFactor = qBound(Common::zoomOutLimit, newValue, Common::zoomInLimit);
    m_applicationContext->pageManager()->currentPageObject()->setZoomFactor(newZoomFactor);

    QPointF offsetPos{m_applicationContext->spatialContext()->offsetPos()};

    if (center == QPoint{-1, -1}) {
        const QSize viewport{canvas()->dimensions() / oldZoomFactor};
        const int width{viewport.width()};
        const int height{viewport.height()};

        center.setX(offsetPos.toPoint().x() + width / 2);
        center.setY(offsetPos.toPoint().y() + height / 2);
    }

    offsetPos.setX(center.x() - (center.x() - offsetPos.x()) * oldZoomFactor / newZoomFactor);
    offsetPos.setY(center.y() - (center.y() - offsetPos.y()) * oldZoomFactor / newZoomFactor);

    cacheGrid().markAllDirty();
    itemCache().clear();
    m_applicationContext->spatialContext()->setOffsetPos(offsetPos);
    m_applicationContext->renderingContext()->markForRender();
    m_applicationContext->renderingContext()->markForUpdate();

    Q_EMIT zoomFactorChanged(newZoomFactor);
}

void RenderingContext::setZoomFactor(qreal newValue)
{
    const qreal newZoomFactor = qBound(Common::zoomOutLimit, newValue, Common::zoomInLimit);
    m_applicationContext->pageManager()->currentPageObject()->setZoomFactor(newZoomFactor);
    Q_EMIT zoomFactorChanged(newZoomFactor);
}

int RenderingContext::fps() const
{
    const QScreen *screen{m_canvas->screen()};
    if (screen) {
        const int refreshRate = qRound(screen->refreshRate());
        return refreshRate > 0 ? refreshRate : 60;
    }

    return 60;
}

void RenderingContext::canvasResized()
{
    m_hasComposedFrame = false;
    const QSize &cellSize{cacheGrid().cellSize()};
    const int width{m_canvas->dimensions().width()};
    const int height{m_canvas->dimensions().height()};
    const int cellW{cellSize.width()};
    const int cellH{cellSize.height()};
    const int rows{static_cast<int>(std::ceil(height / static_cast<double>(cellH)) + 1)};
    const int cols{static_cast<int>(std::ceil(width / static_cast<double>(cellW)) + 1)};

    cacheGrid().clear();
    cacheGrid().setSize(rows * cols * Common::viewportCacheMultiplier);

    itemCache().clear();

    markForRender();
    markForUpdate();
}

void RenderingContext::markForRender()
{
    notePendingWork();
    m_needsReRender = true;
    startFrameTimer();
}

void RenderingContext::markForUpdate()
{
    notePendingWork();
    m_needsUpdate = true;
    m_updateRegion = {};
    startFrameTimer();
}

void RenderingContext::markForUpdate(const QRect &region)
{
    if (region.isEmpty()) return;
    notePendingWork();
    if (!m_needsUpdate) {
        m_updateRegion = region;
    } else if (!m_updateRegion.isEmpty()) {
        m_updateRegion |= region;
    }
    m_needsUpdate = true;
    startFrameTimer();
}

void RenderingContext::notePendingWork()
{
    if (PerfTrace::enabled() && m_pendingSinceNs == 0) {
        m_pendingSinceNs = PerfTrace::nowNs();
    }
}

void RenderingContext::startFrameTimer()
{
    if (m_frameTimer.isActive()) {
        return;
    }
    m_frameTimer.setInterval(std::chrono::nanoseconds{1'000'000'000 / qMax(1, fps())});
    m_frameTimer.start();
}

bool RenderingContext::needsFullComposition(const QPointF &offset, qreal zoom, const QSize &size, bool handlesVisible) const
{
    return !m_hasComposedFrame || m_composedOffset != offset || !qFuzzyCompare(m_composedZoom, zoom) || m_composedSize != size ||
        m_composedHandles || handlesVisible;
}

void RenderingContext::compositionCompleted(const QPointF &offset, qreal zoom, const QSize &size, bool handlesVisible)
{
    m_composedOffset = offset;
    m_composedZoom = zoom;
    m_composedSize = size;
    m_composedHandles = handlesVisible;
    m_hasComposedFrame = true;
}

void RenderingContext::reset()
{
    m_hasComposedFrame = false;
    setZoomFactor(1.0);
    cacheGrid().markAllDirty();
    itemCache().clear();
}

#include "moc_renderingcontext.cpp"
