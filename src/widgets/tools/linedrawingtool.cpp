// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "linedrawingtool.hpp"

#include <memory>

#include "canvas/canvas.hpp"
#include "command/commandhistory.hpp"
#include "command/insertitemcommand.hpp"
#include "command/selectcommand.hpp"
#include "common/renderitems.hpp"
#include "context/applicationcontext.hpp"
#include "context/coordinatetransformer.hpp"
#include "context/renderingcontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/selectioncontext.hpp"
#include "components/toolbar.hpp"
#include "context/uicontext.hpp"
#include "event/event.hpp"
#include "item/factory/itemfactory.hpp"
#include "item/line.hpp"
#include "properties/widgets/propertymanager.hpp"
#include <utility>

LineDrawingTool::LineDrawingTool(ApplicationContext *context)
    : DrawingTool(context)
{
    m_cursor = QCursor(Qt::BlankCursor);

    m_properties = {Property::Type::StrokeWidth, Property::Type::StrokeColor, Property::Type::StrokeStyle, Property::Type::Opacity};
}

void LineDrawingTool::mousePressed(ApplicationContext *context)
{
    const UIContext *uiContext{context->uiContext()};
    if (uiContext->appEvent()->button() == Qt::RightButton && m_isDrawing && m_endSet && curItem->formType() == Item::FormType::Line) {
        // Commit the current bend while the left button is still held.
        const auto &points = curItem->points();
        if (points.size() >= 2 && points[points.size()-2] != points.last())
            curItem->insertPoint(static_cast<int>(points.size()) - 1, curItem->end());
        return;
    }
    if (uiContext->appEvent()->button() == Qt::LeftButton) {
        auto spatialContext{context->spatialContext()};
        CoordinateTransformer &transformer{spatialContext->coordinateTransformer()};

        curItem = std::dynamic_pointer_cast<LineItem>(m_itemFactory->create());

        curItem->setProperty(Property::Type::StrokeWidth, uiContext->propertyManager()->value(Property::Type::StrokeWidth));
        curItem->setProperty(Property::Type::StrokeColor, uiContext->propertyManager()->value(Property::Type::StrokeColor));
        curItem->setProperty(Property::Type::Opacity, uiContext->propertyManager()->value(Property::Type::Opacity));
        curItem->setProperty(Property::Type::StrokeStyle, uiContext->propertyManager()->value(Property::Type::StrokeStyle));

        if (curItem->hasProperty(Property::Type::BackgroundColor)) {
            curItem->setProperty(Property::Type::BackgroundColor, uiContext->propertyManager()->value(Property::Type::BackgroundColor));
        }
        if (curItem->hasProperty(Property::Type::BackgroundStyle)) {
            curItem->setProperty(Property::Type::BackgroundStyle, uiContext->propertyManager()->value(Property::Type::BackgroundStyle));
        }

        curItem->initPoints(transformer.viewToWorld(uiContext->appEvent()->pos()));
        if (curItem->formType() == Item::FormType::Line) curItem->setSmooth(m_smooth);

        m_endSet = false;
        m_isDrawing = true;
    }
}

void LineDrawingTool::mouseMoved(ApplicationContext *context)
{
    if (m_isDrawing) {
        auto spatialContext{context->spatialContext()};
        auto transformer{spatialContext->coordinateTransformer()};
        auto renderingContext{context->renderingContext()};
        auto uiContext{context->uiContext()};

        const QPointF offsetPos{spatialContext->offsetPos()};
        const qreal zoom{renderingContext->zoomFactor()};

        renderingContext->canvas()->paintOverlay([&](QPainter &painter) -> void {
            painter.scale(zoom, zoom);
            curItem->erase(painter, offsetPos);
        });

        const QPointF newEnd{transformer.viewToWorld(uiContext->appEvent()->pos())};

        if (context->uiContext()->appEvent()->modifiers().testFlag(Qt::ShiftModifier)) {
            curItem->setEndWithShift(newEnd);
        } else {
            curItem->setEnd(newEnd);
        }

        renderingContext->canvas()->paintOverlay([&](QPainter &painter) -> void {
            painter.scale(zoom, zoom);
            curItem->draw(painter, offsetPos);
        });

        m_endSet = true;
        renderingContext->markForUpdate();
    }
}

void LineDrawingTool::mouseReleased(ApplicationContext *context)
{
    const UIContext *uiContext{context->uiContext()};

    if (uiContext->appEvent()->button() == Qt::LeftButton && m_isDrawing) {
        m_isDrawing = false;

        if (!m_endSet) {
            curItem.reset();
            return;
        }

        auto spatialContext{context->spatialContext()};
        auto renderingContext{context->renderingContext()};
        auto commandHistory{spatialContext->commandHistory()};
        const auto &points = curItem->points();
        if (points.size() > 3 && points[points.size()-2] == points.last())
            curItem->removePoint(static_cast<int>(points.size())-2);

        QList<std::shared_ptr<Item>> itemVector{curItem};
        commandHistory->push(std::make_shared<InsertItemCommand>(std::move(itemVector)));
        auto *toolbar = context->uiContext()->toolBar();
        if (!toolbar->isToolLocked()) {
            const QList<std::shared_ptr<Item>> selected{curItem};
            context->selectionContext()->setSelectedItems(selected.begin(), selected.end());
        }

        renderingContext->canvas()->setOverlayBg(Qt::transparent);

        renderingContext->markForRender();
        renderingContext->markForUpdate();
        if (!toolbar->isToolLocked()) {
            toolbar->changeTool(Tool::Type::Selection);
        }
    }
}

void LineDrawingTool::cleanup()
{
    m_context->uiContext()->appEvent()->setButton(Qt::LeftButton);
    mouseReleased(m_context);
}
