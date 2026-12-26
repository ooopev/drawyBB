// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QRect>
#include <QPointF>
#include <QSize>
#include <QChronoTimer>
#include "libdrawywidgets_private_export.h"

class Canvas;
class ApplicationContext;
class CacheGrid;
class ItemCache;

class LIBDRAWYWIDGETS_TESTS_EXPORT RenderingContext : public QObject
{
    Q_OBJECT
public:
    explicit RenderingContext(ApplicationContext *context);
    ~RenderingContext() override;

    [[nodiscard]] Canvas *canvas() const;
    CacheGrid &cacheGrid() const;
    ItemCache &itemCache() const;

    void markForRender();
    void markForUpdate();
    void markForUpdate(const QRect &region);
    [[nodiscard]] bool needsFullComposition(const QPointF &offset, qreal zoom, const QSize &size, bool handlesVisible) const;
    void compositionCompleted(const QPointF &offset, qreal zoom, const QSize &size, bool handlesVisible);

    [[nodiscard]] qreal zoomFactor() const;
    void setZoomFactor(qreal newValue);
    void updateZoomFactor(qreal newValue, QPoint center = {-1, -1});
    void zoomIn();
    void zoomOut();
    [[nodiscard]] bool canZoomIn() const;
    [[nodiscard]] bool canZoomOut() const;

    [[nodiscard]] int fps() const;

    void setCanvasBackground(const QColor &color);
    void reset();

Q_SIGNALS:
    void zoomFactorChanged(qreal newZoomFactor);
    void canvasRendered();
    void canvasUpdated();

private:
    void notePendingWork();
    qint64 m_pendingSinceNs{0};
    qint64 m_lastFrameTickNs{0};
    void canvasResized();
    void startFrameTimer();
    Canvas *m_canvas{nullptr};

    QChronoTimer m_frameTimer;

    bool m_needsReRender{false};
    bool m_needsUpdate{false};
    QRect m_updateRegion;
    QPointF m_composedOffset;
    QSize m_composedSize;
    qreal m_composedZoom{0};
    bool m_hasComposedFrame{false};
    bool m_composedHandles{false};

    std::unique_ptr<CacheGrid> m_cacheGrid{nullptr};
    std::unique_ptr<ItemCache> m_itemCache{nullptr};
    ApplicationContext *const m_applicationContext;
};
