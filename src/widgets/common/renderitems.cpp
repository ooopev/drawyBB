// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "renderitems.hpp"

#include <QPointF>
#include <QRectF>
#include <QRegion>
#include <utility>

#include "canvas/canvas.hpp"
#include "context/applicationcontext.hpp"
#include "context/coordinatetransformer.hpp"
#include "context/renderingcontext.hpp"
#include "context/selectioncontext.hpp"
#include "context/spatialcontext.hpp"
#include "data-structures/cachegrid.hpp"
#include "data-structures/quadtree.hpp"
#include "item/itemcache/itemcache.hpp"

void Common::renderCanvas(ApplicationContext *context)
{
    auto &spatial{*context->spatialContext()};
    auto &rendering{*context->renderingContext()};
    auto &transformer{spatial.coordinateTransformer()};
    auto *canvas{rendering.canvas()};

    const QPointF offsetPos{spatial.offsetPos()};
    const qreal zoom = rendering.zoomFactor();
    auto *selection = context->selectionContext();
    const bool handlesVisible = selection->shouldRenderHandles() && !selection->selectedItems().empty();
    const bool fullComposition = rendering.needsFullComposition(offsetPos, zoom, canvas->dimensions(), handlesVisible);

    const QPointF gridOffset{transformer.worldToGrid(offsetPos)};
    const QRectF gridViewport{gridOffset, transformer.viewToGrid(canvas->dimensions())};

    const auto visibleCells{rendering.cacheGrid().queryCells(transformer.round(gridViewport))};

    // Query the quadtree for all dirty cells in one batch.
    QList<std::shared_ptr<CacheCell>> dirtyCells;
    QList<QRectF> dirtyCellRects;
    for (const auto &cell : std::as_const(visibleCells)) {
        if (cell->dirty()) {
            dirtyCells.append(cell);
            dirtyCellRects.append(transformer.gridToWorld(cell->rect()));
        }
    }
    const auto dirtyCellItems{spatial.quadtree().queryItemsPerRect(dirtyCellRects)};

    QList<std::shared_ptr<CacheCell>> cellsToCompose;
    QRegion damage;

    for (qsizetype cellIndex = 0; cellIndex < dirtyCells.size(); cellIndex++) {
        const auto &cell{dirtyCells[cellIndex]};
        const auto &intersectingItems{dirtyCellItems[cellIndex]};
        cell->setHasContent(!intersectingItems.empty());

        const QRectF cellRectF{cell->rect().toRectF()};
        const QPointF topLeft{transformer.gridToWorld(cellRectF.topLeft())};

        if (!intersectingItems.empty()) {
            cell->pixmap().fill(Qt::transparent);
            cell->paint([&](QPainter &painter) {
                for (const auto &item : std::as_const(intersectingItems)) {
                    if (item->needsCaching()) {
                        rendering.itemCache().drawCached(painter, item, transformer.gridToWorld(cellRectF), cellRectF.topLeft());
                    } else {
                        painter.save();
                        painter.scale(zoom, zoom);

                        QTransform cellTransform;
                        cellTransform.translate(topLeft.x(), topLeft.y());
                        painter.setTransform(cellTransform.inverted(), true);

                        painter.setTransform(item->transformObj(), true);
                        item->draw(painter, QPointF{0, 0});
                        painter.restore();
                    }
                }
            });
        }
        cell->setDirty(false);

        if (!fullComposition && cell->hasContent()) {
            cellsToCompose.append(cell);
        }
        if (!fullComposition) {
            damage += transformer.round(transformer.gridToView(cell->rect())).intersected(QRect(QPoint{}, canvas->dimensions()));
        }
    }

    if (fullComposition) {
        for (const auto &cell : std::as_const(visibleCells)) {
            if (cell->hasContent()) {
                cellsToCompose.append(cell);
            }
        }
    }

    if (fullComposition) {
        canvas->paintBoardBackground();
        canvas->paintBoardGrid(offsetPos, zoom);
    } else if (!damage.isEmpty()) {
        canvas->paintBoardBackground(damage);
        canvas->paintBoardGrid(offsetPos, zoom, damage);
    }

    if (!cellsToCompose.empty()) {
        canvas->paintCanvas([&](QPainter &painter) {
            if (!fullComposition) painter.setClipRegion(damage);
            for (const auto &cell : std::as_const(cellsToCompose)) {
                painter.drawPixmap(transformer.round(transformer.gridToView(cell->rect())), cell->pixmap());
            }
        });
    }

    selection->renderHandles();
    rendering.compositionCompleted(offsetPos, zoom, canvas->dimensions(), handlesVisible);
}
