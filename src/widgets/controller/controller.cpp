// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "controller.hpp"

#include <QDateTime>
#include <QPointingDevice>
#include <QWheelEvent>

#include "canvas/canvas.hpp"
#include "command/commandhistory.hpp"
#include "command/insertitemcommand.hpp"
#include "common/constants.hpp"
#include "common/perftrace.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/coordinatetransformer.hpp"
#include "context/renderingcontext.hpp"
#include "context/selectioncontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "data-structures/cachegrid.hpp"
#include "drawy_debug.h"
#include "drawy_perf_debug.h"
#include "event/event.hpp"
#include "item/item.hpp"
#include "item/itemcache/itemcache.hpp"
#include "mime/mimemanager.hpp"
#include "tools/texttool.hpp"

Controller::Controller(ApplicationContext *context, QObject *parent)
    : QObject{parent}
    , m_context{context}
{
    connect(qApp, &QGuiApplication::applicationStateChanged, this, &Controller::applicationStateChanged);
    connect(m_context->uiContext()->toolBar(), &ToolBar::toolChanged, this, [this](Tool &tool) {
        m_clickCount = 0;
        m_lastClickTime = 0;
        if (m_spacePanActive && tool.type() != Tool::Type::Move) {
            m_spacePanActive = false;
        }
    });
}

Controller::~Controller()
{
    qCDebug(DRAWY_LOG) << "Object deleted: Controller";
}

void Controller::mousePressed(QMouseEvent *event)
{
    // No on really clicks in this corner (0, 0) and this solves a
    // bug on Hyprland where it would register a mouse press in this corner
    if (event->pos() == QPoint{0, 0}) {
        return;
    }

    auto toolBar{m_context->uiContext()->toolBar()};
    const Tool::Type toolType{toolBar->curTool().type()};
    const bool usesMultiClick{toolType == Tool::Type::Selection || toolType == Tool::Type::Text};
    if (event->button() == Qt::LeftButton && usesMultiClick) {
        const qint64 lastTime{m_lastClickTime};
        m_lastClickTime = QDateTime::currentMSecsSinceEpoch();
        if (m_lastClickTime - lastTime <= Common::doubleClickInterval && !m_mouseMoved) {
            m_clickCount++;

            if (m_clickCount == 2) {
                mouseDoubleClick(event);
            } else if (m_clickCount == 3) {
                mouseTripleClick(event);
            }
            return;
        } else {
            m_clickCount = 1;
            m_mouseMoved = false;
        }
    } else {
        // Only selection and text tools use double clicks. A quick pen press
        // after switching to the hand tool must still begin a drag.
        m_clickCount = 0;
        m_lastClickTime = 0;
    }

    auto contextEvent{m_context->uiContext()->appEvent()};
    auto canvas{m_context->renderingContext()->canvas()};
    contextEvent->setPos(event->pos(), canvas->scale());
    contextEvent->setButton(event->button());
    contextEvent->setModifiers(event->modifiers());

    if (event->button() == Qt::MiddleButton) {
        m_movingWithMiddleClick = true;
        toolBar->curTool().cleanup();
        toolBar->tool(Tool::Type::Move).mousePressed(m_context);
        return;
    }

    toolBar->curTool().mousePressed(m_context);

    if (event->type() != QEvent::TabletPress) {
        contextEvent->setPressure(1.0);
    }
}

void Controller::mouseDoubleClick(QMouseEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};
    auto canvas{m_context->renderingContext()->canvas()};

    contextEvent->setPos(event->pos(), canvas->scale());
    contextEvent->setButton(event->button());
    contextEvent->setModifiers(event->modifiers());

    toolBar->curTool().mouseDoubleClick(m_context);
}

void Controller::mouseTripleClick(QMouseEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};
    auto canvas{m_context->renderingContext()->canvas()};

    contextEvent->setPos(event->pos(), canvas->scale());
    contextEvent->setButton(event->button());
    contextEvent->setModifiers(event->modifiers());

    toolBar->curTool().mouseTripleClick(m_context);
}

void Controller::mouseMoved(QMouseEvent *event)
{
    const bool trace = PerfTrace::enabled();
    const qint64 started = trace ? PerfTrace::nowNs() : 0;
    m_mouseMoved = true;

    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};
    auto canvas{m_context->renderingContext()->canvas()};

    contextEvent->setPos(event->pos(), canvas->scale());
    contextEvent->setButton(event->button());
    contextEvent->setModifiers(event->modifiers());

    if (m_movingWithMiddleClick) {
        toolBar->tool(Tool::Type::Move).mouseMoved(m_context);
    } else {
        toolBar->curTool().mouseMoved(m_context);
    }

    if (trace) {
        const qint64 elapsed = PerfTrace::nowNs() - started;
        if (elapsed >= PerfTrace::thresholdNs()) {
            qCWarning(DRAWY_PERF_LOG).nospace()
                << "stage=tool_move total_ms=" << PerfTrace::milliseconds(elapsed)
                << " tool=" << int(m_movingWithMiddleClick ? Tool::Type::Move : toolBar->curTool().type())
                << " middle_pan=" << m_movingWithMiddleClick;
        }
    }
}

void Controller::mouseReleased(QMouseEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};
    auto canvas{m_context->renderingContext()->canvas()};

    contextEvent->setPos(event->pos(), canvas->scale());
    contextEvent->setButton(event->button());
    contextEvent->setModifiers(event->modifiers());

    if (event->button() == Qt::MiddleButton) {
        m_movingWithMiddleClick = false;
        toolBar->tool(Tool::Type::Move).mouseReleased(m_context);
        canvas->setCursor(toolBar->curTool().cursor());
        return;
    }

    toolBar->curTool().mouseReleased(m_context);
}

void Controller::tablet(QTabletEvent *event)
{
    auto ev{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};

    if (!m_usingStylusEraser && event->pointerType() == QPointingDevice::PointerType::Eraser) {
        m_usingStylusEraser = true;
        toolBar->curTool().cleanup();

        const Tool::Type oldTool = toolBar->curTool().type();
        toolBar->changeTool(m_stashedTool);
        m_stashedTool = oldTool;
    }

    if (m_usingStylusEraser && event->pointerType() != QPointingDevice::PointerType::Eraser) {
        m_usingStylusEraser = false;
        toolBar->curTool().cleanup();

        const Tool::Type oldTool = toolBar->curTool().type();
        toolBar->changeTool(m_stashedTool);
        m_stashedTool = oldTool;
    }

    constexpr qreal targetRangeStart{0};
    constexpr qreal targetRangeEnd{1.0};

    // transform the pressure to fit within this range
    ev->setPressure(event->pressure() * (targetRangeEnd - targetRangeStart) + targetRangeStart);

    toolBar->curTool().tablet(m_context);
}

void Controller::keyPressed(QKeyEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};

    contextEvent->setKey(event->key());
    contextEvent->setModifiers(event->modifiers());
    contextEvent->setText(event->text());

    bool editingText = false;
    Tool &curTool = toolBar->curTool();
    if (curTool.type() == Tool::Type::Text) {
        auto *textTool = dynamic_cast<TextTool *>(&curTool);
        const auto item = textTool == nullptr ? nullptr : textTool->curItem();
        editingText = item && item->mode() == TextItem::Mode::Edit;
    }

    // Tablet key bindings can arrive as text without matching QAction's key sequence.
    if (!editingText && !event->isAutoRepeat()) {
        const QChar character = event->text().size() == 1 ? event->text().front().toLower() : QChar{};
        // X11 keycodes 34 and 35 are the physical [ and ] keys on this layout.
        const bool x11 = QGuiApplication::platformName() == QStringLiteral("xcb");
        if (event->key() == Qt::Key_BracketLeft || event->key() == int(u'Х') || character == u'[' || character == u'х' ||
            (x11 && event->nativeScanCode() == 34)) {
            toolBar->selectPreviousTool();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_BracketRight || event->key() == int(u'Ъ') || character == u']' || character == u'ъ' ||
            (x11 && event->nativeScanCode() == 35)) {
            toolBar->selectNextTool();
            event->accept();
            return;
        }
    }

    if (event->key() == Qt::Key_Space && !event->isAutoRepeat() && !m_spacePanActive) {
        if (!editingText) {
            m_spacePanPreviousTool = curTool.type();
            m_spacePanActive = true;
            toolBar->changeTool(Tool::Type::Move);
            return;
        }
    }

    toolBar->curTool().keyPressed(m_context);
}

void Controller::keyReleased(QKeyEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};

    contextEvent->setKey(event->key());
    contextEvent->setModifiers(event->modifiers());
    contextEvent->setText(event->text());

    if (event->key() == Qt::Key_Space && !event->isAutoRepeat() && m_spacePanActive) {
        m_spacePanActive = false;
        toolBar->changeTool(m_spacePanPreviousTool);
        return;
    }

    toolBar->curTool().keyReleased(m_context);
}

void Controller::inputMethodInvoked(QInputMethodEvent *event)
{
    auto contextEvent{m_context->uiContext()->appEvent()};
    auto toolBar{m_context->uiContext()->toolBar()};

    contextEvent->setPreeditString(event->preeditString(), event->attributes());
    contextEvent->setCommitString(event->commitString(), event->replacementStart(), event->replacementLength());

    toolBar->curTool().inputMethodInvoked(m_context);
}

void Controller::inputMethodQueryInvoked(Qt::InputMethodQuery query, QVariant *value)
{
    auto toolBar{m_context->uiContext()->toolBar()};
    *value = toolBar->curTool().inputMethodQueryInvoked(m_context, query);
}

void Controller::leave([[maybe_unused]] QEvent *event)
{
    auto toolBar{m_context->uiContext()->toolBar()};

    toolBar->curTool().leave(m_context);
}

void Controller::dragEnter(QDragEnterEvent *event)
{
    m_droppedItems = m_context->mimeManager()->readData(*event->mimeData());

    if (m_droppedItems.isEmpty()) {
        return;
    }

    event->acceptProposedAction();

    m_context->renderingContext()->canvas()->setOverlayBg(Qt::transparent);
    dragMove(event);
}

void Controller::dragMove(QDragMoveEvent *event)
{
    auto *canvas{m_context->renderingContext()->canvas()};

    auto contextEvent{m_context->uiContext()->appEvent()};
    contextEvent->setPos(event->position().toPoint(), canvas->scale());
    contextEvent->setModifiers(event->modifiers());

    const QPointF offsetPos{m_context->spatialContext()->offsetPos()};
    const qreal zoom{m_context->renderingContext()->zoomFactor()};

    canvas->paintOverlay([&](QPainter &painter) -> void {
        painter.scale(zoom, zoom);

        for (const auto &item : std::as_const(m_droppedItems)) {
            item->erase(painter, offsetPos);
        }
    });

    QRectF boundingBox;

    for (const auto &item : std::as_const(m_droppedItems)) {
        boundingBox |= item->boundingBox();
    }

    auto transformer{m_context->spatialContext()->coordinateTransformer()};

    for (const auto &item : std::as_const(m_droppedItems)) {
        const auto transform{item->transformObj().inverted()};

        const auto localInitialPos{transform.map(boundingBox.center())};
        const auto localFinalPos{transform.map(transformer.viewToWorld(contextEvent->pos()))};

        const auto localDelta{localFinalPos - localInitialPos};

        item->translate(localDelta);
    }

    canvas->paintOverlay([&](QPainter &painter) -> void {
        painter.scale(zoom, zoom);

        painter.translate(-offsetPos);

        for (const auto &item : std::as_const(m_droppedItems)) {
            painter.save();
            painter.setTransform(item->transformObj(), true);
            item->draw(painter, QPointF{0, 0});
            painter.restore();
        }
    });

    m_context->renderingContext()->markForUpdate();
}

void Controller::dragLeave()
{
    auto *canvas{m_context->renderingContext()->canvas()};

    const QPointF offsetPos{m_context->spatialContext()->offsetPos()};
    const qreal zoom{m_context->renderingContext()->zoomFactor()};

    canvas->paintOverlay([&](QPainter &painter) -> void {
        painter.scale(zoom, zoom);

        for (const auto &item : std::as_const(m_droppedItems)) {
            item->erase(painter, offsetPos);
        }
    });

    m_droppedItems = {};

    m_context->renderingContext()->markForUpdate();
}

void Controller::drop()
{
    auto commandHistory{m_context->spatialContext()->commandHistory()};
    commandHistory->push(std::make_shared<InsertItemCommand>(m_droppedItems));

    m_context->selectionContext()->setSelectedItems(m_droppedItems.begin(), m_droppedItems.end());

    dragLeave();

    m_context->renderingContext()->markForRender();
    m_context->renderingContext()->markForUpdate();
}

void Controller::applicationStateChanged(const Qt::ApplicationState state)
{
    if (state == Qt::ApplicationInactive || state == Qt::ApplicationSuspended) {
        QGuiApplication::inputMethod()->reset();

        const QList<QInputMethodEvent::Attribute> attributes;
        QInputMethodEvent event(QString(), attributes);
        inputMethodInvoked(&event);
    }
}

void Controller::zoomAt(const QPoint &pos, const qreal delta)
{
    if (delta == 0) {
        return;
    }

    auto *rendering = m_context->renderingContext();
    auto *spatial = m_context->spatialContext();
    auto *canvas = rendering->canvas();
    if (canvas->overlayDirty()) {
        canvas->setOverlayBg(Qt::transparent);
    }
    const qreal oldZoom = rendering->zoomFactor();
    const qreal newZoom = qBound(Common::zoomOutLimit,
                                oldZoom * std::pow(Common::zoomMultiplier, delta),
                                Common::zoomInLimit);
    if (qFuzzyCompare(oldZoom, newZoom)) {
        return;
    }

    // Keep the world point below the cursor fixed while scaling. The frame timer
    // coalesces wheel events, and renderCanvas only queries visible cache cells.
    const QPointF cursor = QPointF(pos) * canvas->scale();
    spatial->setOffsetPos(spatial->offsetPos() + cursor / oldZoom - cursor / newZoom);
    rendering->setZoomFactor(newZoom);
    rendering->cacheGrid().markAllDirty();
    rendering->itemCache().clear();
    rendering->markForRender();
    rendering->markForUpdate();
}

void Controller::wheel(QWheelEvent *event)
{
    const QPointF &offsetPos{m_context->spatialContext()->offsetPos()};
    auto canvas{m_context->renderingContext()->canvas()};
    auto contextEvent{m_context->uiContext()->appEvent()};
    const qreal zoomFactor{m_context->renderingContext()->zoomFactor()};

    contextEvent->setPos(event->position().toPoint(), canvas->scale());
    contextEvent->setModifiers(event->modifiers());

    if (event->modifiers() & Qt::ControlModifier) {
        const qreal delta = event->angleDelta().y() != 0
            ? event->angleDelta().y() / 120.0
            : event->pixelDelta().y() / 120.0;
        if (delta != 0) {
            zoomAt(event->position().toPoint(), delta);
        }
        return;
    }

    if (canvas->overlayDirty()) {
        canvas->setOverlayBg(canvas->overlayBg());
    }

    // temporary fix for adding shift modifier as horizontal modifier until shift as the horizontal modifier is not added as kde's defaults
    if (event->modifiers() & Qt::ShiftModifier) {
        const QPoint scroll = event->pixelDelta().isNull() ? event->angleDelta() : event->pixelDelta();
        const QPointF scrollDelta{scroll.y() != 0 ? QPointF{static_cast<qreal>(scroll.y()), 0.0} : QPointF{scroll}};

        m_context->spatialContext()->setOffsetPos(offsetPos - scrollDelta / zoomFactor);
        m_context->renderingContext()->markForRender();
        m_context->renderingContext()->markForUpdate();

        QGuiApplication::inputMethod()->update(Qt::ImQueryInput);
        return;
    }

    const QPoint scroll = event->pixelDelta().isNull() ? event->angleDelta() : event->pixelDelta();
    m_context->spatialContext()->setOffsetPos(offsetPos - QPointF(scroll) / zoomFactor);

    m_context->renderingContext()->markForRender();
    m_context->renderingContext()->markForUpdate();

    QGuiApplication::inputMethod()->update(Qt::ImQueryInput);
}

void Controller::nativeGesture(QNativeGestureEvent *event)
{
    if (event->gestureType() != Qt::ZoomNativeGesture) {
        return;
    }

    m_pinchAccumulator += event->value();

    constexpr qreal pinchThreshold{0.05};
    if (m_pinchAccumulator >= pinchThreshold) {
        while (m_pinchAccumulator >= pinchThreshold) {
            zoomAt(event->position().toPoint(), 1);
            m_pinchAccumulator -= pinchThreshold;
        }
    } else if (m_pinchAccumulator <= -pinchThreshold) {
        while (m_pinchAccumulator <= -pinchThreshold) {
            zoomAt(event->position().toPoint(), -1);
            m_pinchAccumulator += pinchThreshold;
        }
    }
}

#include "moc_controller.cpp"
