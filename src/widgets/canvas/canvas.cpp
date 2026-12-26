// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "canvas.hpp"
#include "common/boardappearance.hpp"
#include "common/perftrace.hpp"
#include "drawy_perf_debug.h"

#include <QResizeEvent>
#include <QPaintEvent>
#include <QScreen>
#include <QShowEvent>
#include <QCursor>
#include <QImageReader>
#include <QLinearGradient>
#include <QRadialGradient>
#include <cmath>

namespace
{
QRect cursorUpdateRect(const QPointF &pos)
{
    constexpr qreal radius = 12.0;
    return QRectF(pos.x() - radius, pos.y() - radius, radius * 2, radius * 2).toAlignedRect();
}
}

Canvas::Canvas(QWidget *parent)
    : QWidget{parent}
    , m_scale{devicePixelRatioF()}
    , m_maxSize(m_sizeHint)
{
    m_sizeHint = screen()->size() * m_scale;

    m_canvas = std::make_unique<QPixmap>(m_sizeHint);
    m_overlay = std::make_unique<QPixmap>(m_sizeHint);

    setCanvasBg(QColor{18, 18, 18});
    setOverlayBg(Qt::transparent);

    setTabletTracking(true);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_InputMethodEnabled);

    setFocusPolicy(Qt::ClickFocus);
    setContextMenuPolicy(Qt::CustomContextMenu);

    setAcceptDrops(true);
}

void Canvas::setDrawingCursorEnabled(bool enabled)
{
    if (m_drawingCursorEnabled == enabled) return;
    m_drawingCursorEnabled = enabled;
    m_drawingCursorVisible = enabled && rect().contains(mapFromGlobal(QCursor::pos()));
    m_drawingCursorPos = mapFromGlobal(QCursor::pos());
    update();
}

void Canvas::updateDrawingCursor(const QPointF &pos)
{
    if (!m_drawingCursorEnabled) return;
    const QPointF oldPos = m_drawingCursorPos;
    m_drawingCursorPos = pos;
    m_drawingCursorVisible = true;
    update(cursorUpdateRect(oldPos));
    update(cursorUpdateRect(pos));
}

Canvas::~Canvas() = default;

QSize Canvas::sizeHint() const
{
    return m_sizeHint;
}

QColor Canvas::canvasBg() const
{
    return m_canvasBg;
}

QColor Canvas::overlayBg() const
{
    return m_overlayBg;
}

void Canvas::setCanvasBg(const QColor &color)
{
    if (m_canvasBg == color) return;
    m_backgroundCache = {};
    m_canvasBg = color;
    m_canvas->fill(color);
}

void Canvas::setBoardBackground(const QString &mode, const QString &wallpaperPath)
{
    if (m_boardBackgroundMode == mode && m_wallpaperPath == wallpaperPath) return;
    m_boardBackgroundMode = mode;
    m_wallpaperPath = wallpaperPath;
    m_backgroundCache = {};
}

void Canvas::paintBoardBackground(const QRegion &region)
{
    if (m_backgroundCache.size() != m_canvas->size()) {
        m_backgroundCache = QPixmap(m_canvas->size());
        m_backgroundCache.fill(m_canvasBg);
        QPainter background(&m_backgroundCache);
        const QRect rect = m_backgroundCache.rect();
        const QColor accent = BoardAppearance::accent();
        const bool dark = m_canvasBg.lightnessF() < 0.5;
        const auto mixed = [](const QColor &first, const QColor &second, qreal amount) {
            return QColor::fromRgbF(first.redF() * (1.0 - amount) + second.redF() * amount,
                                    first.greenF() * (1.0 - amount) + second.greenF() * amount,
                                    first.blueF() * (1.0 - amount) + second.blueF() * amount);
        };
        const auto glow = [&](const QPointF &center, qreal radius, const QColor &color) {
            QRadialGradient light(center, radius);
            light.setColorAt(0.0, color);
            QColor transparent = color;
            transparent.setAlpha(0);
            light.setColorAt(1.0, transparent);
            background.fillRect(rect, light);
        };

        if (m_boardBackgroundMode == QLatin1String("gradient")) {
            const QColor tone = dark ? mixed(m_canvasBg, Qt::black, 0.26) : mixed(m_canvasBg, Qt::black, 0.07);
            QLinearGradient base(rect.topLeft(), rect.bottomRight());
            base.setColorAt(0.0, mixed(tone, accent, dark ? 0.07 : 0.04));
            base.setColorAt(0.52, tone);
            base.setColorAt(1.0, mixed(tone, Qt::black, dark ? 0.14 : 0.06));
            background.fillRect(rect, base);

            glow(QPointF(rect.width() * 0.84, rect.height() * 0.10), rect.width() * 0.85,
                 mixed(tone, accent, dark ? 0.17 : 0.10));
            glow(QPointF(rect.width() * 0.10, rect.height() * 0.92), rect.width() * 0.75,
                 mixed(tone, accent, dark ? 0.08 : 0.05));
        } else if (m_boardBackgroundMode == QLatin1String("wallpaper") && !m_wallpaperPath.isEmpty()) {
            QImageReader reader(m_wallpaperPath);
            reader.setAutoTransform(true);
            const QSize sourceSize = reader.size();
            if (sourceSize.isValid()) {
                QSize decodeSize = sourceSize.scaled(rect.size(), Qt::KeepAspectRatioByExpanding);
                if (decodeSize.width() > 4096 || decodeSize.height() > 4096) {
                    decodeSize.scale(QSize(4096, 4096), Qt::KeepAspectRatio);
                }
                reader.setScaledSize(decodeSize);
            }
            const QImage image = reader.read();
            if (!image.isNull()) {
                const QPixmap picture = QPixmap::fromImage(image);
                const QSize target = picture.size().scaled(rect.size(), Qt::KeepAspectRatioByExpanding);
                const QPoint topLeft((rect.width() - target.width()) / 2, (rect.height() - target.height()) / 2);
                background.setRenderHint(QPainter::SmoothPixmapTransform);
                background.drawPixmap(QRect(topLeft, target), picture);
                QColor tint = m_canvasBg;
                tint.setAlpha(dark ? 115 : 85);
                background.fillRect(rect, tint);
                QLinearGradient wash(rect.topLeft(), rect.bottomRight());
                QColor highlight = accent;
                highlight.setAlpha(dark ? 38 : 20);
                QColor shade = m_canvasBg;
                shade.setAlpha(dark ? 100 : 55);
                wash.setColorAt(0.0, highlight);
                wash.setColorAt(0.55, QColor(0, 0, 0, 0));
                wash.setColorAt(1.0, shade);
                background.fillRect(rect, wash);
            }
        }
        if (m_boardBackgroundMode != QLatin1String("solid")) {
            QRadialGradient vignette(QPointF(rect.width() * 0.51, rect.height() * 0.48),
                                     std::hypot(rect.width(), rect.height()) * 0.62);
            vignette.setColorAt(0.0, QColor(0, 0, 0, 0));
            vignette.setColorAt(0.55, QColor(0, 0, 0, 0));
            QColor edge = dark ? QColor(0, 0, 0, 55) : mixed(m_canvasBg, Qt::black, 0.20);
            if (!dark) edge.setAlpha(38);
            vignette.setColorAt(1.0, edge);
            background.fillRect(rect, vignette);
        }
    }

    QPainter painter(m_canvas.get());
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    if (region.isEmpty()) {
        painter.drawPixmap(0, 0, m_backgroundCache);
    } else {
        for (const QRect &rect : region) {
            painter.drawPixmap(rect, m_backgroundCache, rect);
        }
    }
}

void Canvas::setBoardGridEnabled(bool enabled)
{
    m_boardGridEnabled = enabled;
}

void Canvas::paintBoardGrid(const QPointF &worldOffset, qreal zoom, const QRegion &region)
{
    if (!m_boardGridEnabled || zoom <= 0) return;

    constexpr qreal spacing = 40.0;
    QColor minor = BoardAppearance::accent();
    QColor major = minor;
    minor.setAlpha(24);
    major.setAlpha(50);
    const bool showMinor = spacing * zoom >= 15.0;
    QPainter painter(m_canvas.get());
    painter.setRenderHint(QPainter::Antialiasing, false);
    if (!region.isEmpty()) painter.setClipRegion(region);

    const QRect limits = region.isEmpty() ? m_canvas->rect() : region.boundingRect().intersected(m_canvas->rect());

    const auto drawAxis = [&](qreal offset, int start, int end, bool vertical) {
        const qint64 first = static_cast<qint64>(std::floor((offset + start / zoom) / spacing));
        const qint64 last = static_cast<qint64>(std::ceil((offset + end / zoom) / spacing));
        for (qint64 index = first; index <= last; ++index) {
            const bool isMajor = index % 5 == 0;
            if (!showMinor && !isMajor) continue;
            painter.setPen(QPen(isMajor ? major : minor, 1));
            const qreal position = std::floor((index * spacing - offset) * zoom) + 0.5;
            if (vertical) painter.drawLine(QPointF(position, 0), QPointF(position, m_canvas->height()));
            else painter.drawLine(QPointF(0, position), QPointF(m_canvas->width(), position));
        }
    };
    drawAxis(worldOffset.x(), limits.left(), limits.right(), true);
    drawAxis(worldOffset.y(), limits.top(), limits.bottom(), false);
}

void Canvas::setOverlayBg(const QColor &color)
{
    m_overlayBg = color;
    m_overlay->fill(color);

    m_isOverlayDirty = (color != Qt::transparent);
}

void Canvas::paintCanvas(const std::function<void(QPainter &)> &paintFunc)
{
    QPainter painter{m_canvas.get()};
    painter.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);

    paintFunc(painter);
}

void Canvas::paintOverlay(const std::function<void(QPainter &)> &paintFunc)
{
    QPainter painter{m_overlay.get()};
    painter.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);

    paintFunc(painter);

    // assumes something must have been drawn on the overlay if this
    // function was used
    m_isOverlayDirty = true;
}

void Canvas::paintOverlayRegion(const QRect &region, const std::function<void(QPainter &)> &paintFunc)
{
    const QRect clipped = region.intersected(m_overlay->rect());
    if (clipped.isEmpty()) return;

    QPainter painter{m_overlay.get()};
    painter.setClipRect(clipped);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(clipped, m_overlayBg);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
    paintFunc(painter);
    m_isOverlayDirty = true;
}

qreal Canvas::scale() const
{
    return m_scale;
}

void Canvas::setScale(const qreal scale)
{
    if (scale == 0 || m_scale == 0) {
        return;
    }

    m_sizeHint = (m_sizeHint * scale) / m_scale;

    if (scale > m_scale) {
        m_maxSize = m_sizeHint;
    }
    m_scale = scale;
    resize();
}

QSize Canvas::dimensions() const
{
    return size() * m_scale;
}

// PROTECTED
void Canvas::paintEvent(QPaintEvent *event)
{
    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    QPainter painter{this};
    painter.scale(1.0 / m_scale, 1.0 / m_scale);

    for (const QRect &exposed : event->region()) {
        const QRect source = QRectF(exposed.x() * m_scale, exposed.y() * m_scale,
                                    exposed.width() * m_scale, exposed.height() * m_scale)
                                 .toAlignedRect()
                                 .intersected(QRect(QPoint{}, dimensions()));
        if (source.isEmpty()) continue;
        if (m_canvas) painter.drawPixmap(QRectF(source), *m_canvas, QRectF(source));
        if (m_overlay) painter.drawPixmap(QRectF(source), *m_overlay, QRectF(source));
    }
    if (m_drawingCursorEnabled && m_drawingCursorVisible) {
        painter.resetTransform();
        painter.setRenderHint(QPainter::Antialiasing);
        constexpr qreal glowRadius = 9.0;
        QColor glow = BoardAppearance::accent();
        glow.setAlpha(115);
        QRadialGradient halo(m_drawingCursorPos, glowRadius);
        halo.setColorAt(0.0, QColor(255, 255, 255, 175));
        halo.setColorAt(0.25, glow);
        glow.setAlpha(0);
        halo.setColorAt(1.0, glow);
        painter.setPen(Qt::NoPen);
        painter.setBrush(halo);
        painter.drawEllipse(m_drawingCursorPos, glowRadius, glowRadius);
        painter.setBrush(QColor(255, 255, 255, 245));
        painter.drawEllipse(m_drawingCursorPos, 2.0, 2.0);
    }
    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=paint_event total_ms=" << PerfTrace::milliseconds(elapsed)
                << " dirty_rect=" << event->rect() << " region_rects=" << event->region().rectCount()
                << " canvas_size=" << dimensions() << " cursor=" << m_drawingCursorVisible;
        }
    }
}

void Canvas::resizeEvent(QResizeEvent *event)
{
    setScale(devicePixelRatioF());
    resize();

    Q_EMIT resizeEventCalled();

    QWidget::resizeEvent(event);
}

void Canvas::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_scale != devicePixelRatioF()) {
        setScale(devicePixelRatioF());
        Q_EMIT resizeEventCalled();
    }
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    updateDrawingCursor(event->position());
    Q_EMIT mousePressed(event);
    QWidget::mousePressEvent(event);
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    updateDrawingCursor(event->position());
    Q_EMIT mouseMoved(event);
    QWidget::mouseMoveEvent(event);
    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=mouse_event total_ms=" << PerfTrace::milliseconds(elapsed)
                << " source=" << int(event->source()) << " buttons=" << int(event->buttons());
        }
    }
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    updateDrawingCursor(event->position());
    Q_EMIT mouseReleased(event);
    QWidget::mouseReleaseEvent(event);
}

void Canvas::keyPressEvent(QKeyEvent *event)
{
    Q_EMIT keyPressed(event);
    QWidget::keyPressEvent(event);
}

void Canvas::keyReleaseEvent(QKeyEvent *event)
{
    Q_EMIT keyReleased(event);
    QWidget::keyReleaseEvent(event);
}

void Canvas::inputMethodEvent(QInputMethodEvent *event)
{
    Q_EMIT inputMethodInvoked(event);
    QWidget::inputMethodEvent(event);
}

QVariant Canvas::inputMethodQuery(const Qt::InputMethodQuery query) const
{
    QVariant value;
    Q_EMIT inputMethodQueryInvoked(query, &value);
    if (value.isValid()) {
        return value;
    }
    return QWidget::inputMethodQuery(query);
}

void Canvas::tabletEvent(QTabletEvent *event)
{
    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    Q_EMIT tablet(event);
    QWidget::tabletEvent(event);
    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=tablet_event total_ms=" << PerfTrace::milliseconds(elapsed)
                << " type=" << int(event->type()) << " pressure=" << event->pressure();
        }
    }
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    Q_EMIT wheel(event);
    QWidget::wheelEvent(event);
    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=wheel_event total_ms=" << PerfTrace::milliseconds(elapsed)
                << " modifiers=" << int(event->modifiers());
        }
    }
}

void Canvas::leaveEvent(QEvent *event)
{
    if (m_drawingCursorVisible) {
        m_drawingCursorVisible = false;
        update(cursorUpdateRect(m_drawingCursorPos));
    }
    Q_EMIT leave(event);
    QWidget::leaveEvent(event);
}

void Canvas::dragEnterEvent(QDragEnterEvent *event)
{
    Q_EMIT dragEnter(event);
    QWidget::dragEnterEvent(event);
}

void Canvas::dragMoveEvent(QDragMoveEvent *event)
{
    Q_EMIT dragMove(event);
    QWidget::dragMoveEvent(event);
}

void Canvas::dragLeaveEvent(QDragLeaveEvent *event)
{
    Q_EMIT dragLeave(event);
    QWidget::dragLeaveEvent(event);
}

void Canvas::dropEvent(QDropEvent *event)
{
    Q_EMIT drop(event);
    QWidget::dropEvent(event);
}

bool Canvas::event(QEvent *event)
{
    if (event->type() == QEvent::NativeGesture) {
        auto *gestureEvent = static_cast<QNativeGestureEvent *>(event);
        Q_EMIT nativeGesture(gestureEvent);
        return true;
    }

    if (event->type() == QEvent::KeyPress) {
        QKeyEvent *ev = dynamic_cast<QKeyEvent *>(event);
        if (ev && ((ev->key() == Qt::Key_Tab) || (ev->key() == Qt::Key_Backtab))) {
            Q_EMIT keyPressed(ev);
            return true;
        }
    } else if (event->type() == QEvent::DevicePixelRatioChange || event->type() == QEvent::ScreenChangeInternal) {
        if (m_scale != devicePixelRatioF()) {
            setScale(devicePixelRatioF());
            Q_EMIT resizeEventCalled();
        }
    }
    return QWidget::event(event);
}

void Canvas::resize()
{
    if (m_canvas->paintingActive() || m_overlay->paintingActive()) {
        return;
    }

    const QSize oldSize{m_canvas->size()};
    const QSize newSize{size() * m_scale};
    m_maxSize.setWidth(std::max(oldSize.width(), newSize.width()));
    m_maxSize.setHeight(std::max(oldSize.height(), newSize.height()));

    std::unique_ptr<QPixmap> canvas{new QPixmap(m_maxSize)};
    std::unique_ptr<QPixmap> overlay{new QPixmap(m_maxSize)};

    canvas->fill(canvasBg());
    overlay->fill(overlayBg());

    QPainter canvasPainter{canvas.get()};
    QPainter overlayPainter{overlay.get()};
    canvasPainter.drawPixmap(0, 0, *m_canvas);
    overlayPainter.drawPixmap(0, 0, *m_overlay);

    m_canvas = std::move(canvas);
    m_overlay = std::move(overlay);

    canvasPainter.end();
    overlayPainter.end();
}

bool Canvas::overlayDirty() const
{
    return m_isOverlayDirty;
}

// returns a copy of the content on the canvas
QPixmap Canvas::canvasPixmap() const
{
    return QPixmap{*m_canvas};
}

QPixmap Canvas::overlayPixmap() const
{
    return QPixmap{*m_overlay};
}

#include "moc_canvas.cpp"
