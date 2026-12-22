// SPDX-FileCopyrightText: 2026 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lineresizeitemcommand.hpp"

#include <utility>

#include "context/applicationcontext.hpp"
#include "context/coordinatetransformer.hpp"
#include "context/renderingcontext.hpp"
#include "context/spatialcontext.hpp"
#include "data-structures/cachegrid.hpp"
#include "drawy_command_debug.h"
#include "item/item.hpp"
#include "item/line.hpp"
#include "data-structures/quadtree.hpp"
#include <KLocalizedString>

LineResizeItemCommand::LineResizeItemCommand(QList<std::shared_ptr<Item>> items, const QPointF initialPos, const QPointF finalPos, const HandleType handleType, int pointIndex)
    : ItemCommand{std::move(items)}
    , m_initialPos{initialPos}
    , m_finalPos{finalPos}
    , m_handleType{handleType}
    , m_pointIndex{pointIndex}
{
    qCDebug(DRAWY_COMMAND_LOG) << "LineResizeItemCommand" << m_items.count();
    Q_ASSERT(m_items.size() == 1);
}

void LineResizeItemCommand::redo(ApplicationContext *context)
{
    auto &transformer{context->spatialContext()->coordinateTransformer()};
    auto &cacheGrid{context->renderingContext()->cacheGrid()};

    auto item{std::dynamic_pointer_cast<LineItem>(m_items.front())};

    cacheGrid.markDirty(transformer.worldToGrid(item->boundingBox()).toAlignedRect());
    context->spatialContext()->quadtree().deleteItem(item);

    switch (m_handleType) {
    case HandleType::Start: {
        item->setStart(m_finalPos);
        break;
    }
    case HandleType::End: {
        item->setEnd(m_finalPos);
        break;
    }
    case HandleType::Point: item->setPoint(m_pointIndex, m_finalPos); break;
    case HandleType::Insert: item->insertPoint(m_pointIndex, m_finalPos); break;
    }

    context->spatialContext()->quadtree().insertItem(item);
    cacheGrid.markDirty(transformer.worldToGrid(item->boundingBox()).toAlignedRect());
}

void LineResizeItemCommand::undo(ApplicationContext *context)
{
    auto &transformer{context->spatialContext()->coordinateTransformer()};
    auto &cacheGrid{context->renderingContext()->cacheGrid()};

    auto item{std::dynamic_pointer_cast<LineItem>(m_items.front())};

    cacheGrid.markDirty(transformer.worldToGrid(item->boundingBox()).toAlignedRect());
    context->spatialContext()->quadtree().deleteItem(item);

    switch (m_handleType) {
    case HandleType::Start: {
        item->setStart(m_initialPos);
        break;
    }
    case HandleType::End: {
        item->setEnd(m_initialPos);
        break;
    }
    case HandleType::Point: item->setPoint(m_pointIndex, m_initialPos); break;
    case HandleType::Insert: item->removePoint(m_pointIndex); break;
    }

    context->spatialContext()->quadtree().insertItem(item);
    cacheGrid.markDirty(transformer.worldToGrid(item->boundingBox()).toAlignedRect());
}

QString LineResizeItemCommand::text() const
{
    return i18n("Resize Line");
}

#include "moc_lineresizeitemcommand.cpp"
