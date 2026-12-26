// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "cachegrid.hpp"

#include "drawy_debug.h"
#include <QPainter>

CacheCell::CacheCell(const QPoint &point, const QSize &size, const QPoint &origin)
    : m_point{point}
    , m_origin{origin}
    , m_dirty{true}
    , m_size{size}
{
}

CacheCell::~CacheCell()
{
}

const QPoint &CacheCell::point() const
{
    return m_point;
}

bool CacheCell::dirty() const
{
    return m_dirty;
}

QPixmap &CacheCell::pixmap() const
{
    if (!m_pixmap) {
        m_pixmap = std::make_unique<QPixmap>(m_size);
        m_pixmap->fill(Qt::transparent);
    }
    return *m_pixmap;
}

bool CacheCell::hasPixmap() const
{
    return bool(m_pixmap);
}

void CacheCell::paint(const std::function<void(QPainter &)> &paintFunc)
{
    QPainter painter{&pixmap()};
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setClipRegion(m_pixmap->rect());

    paintFunc(painter);
}

QRect CacheCell::rect() const
{
    const int cellW{cellSize().width()};
    const int cellH{cellSize().height()};
    const QPoint cellPos{m_origin.x() + point().x() * cellW, m_origin.y() + point().y() * cellH};
    return {cellPos.x(), cellPos.y(), cellW, cellH};
}

void CacheCell::setDirty(bool dirty)
{
    m_dirty = dirty;
}

bool CacheCell::hasContent() const
{
    return m_hasContent;
}

void CacheCell::setHasContent(bool hasContent)
{
    m_hasContent = hasContent;
}

const QSize &CacheCell::cellSize() const
{
    return m_size;
}

CacheGrid::CacheGrid(int maxSize, const QSize &cellSize, const QPoint &origin)
    : m_cellSize{cellSize}
    , m_origin{origin}
{
    m_headCell->nextCell = m_tailCell;
    m_tailCell->prevCell = m_headCell;

    if (maxSize == 0) {
        throw std::logic_error("maxSize can not be zero for the cache grid");
    }
    m_maxSize = maxSize;
}

CacheGrid::~CacheGrid()
{
    qCDebug(DRAWY_LOG) << "Object deleted: CacheGrid";
}

QList<std::shared_ptr<CacheCell>> CacheGrid::queryCells(const QRect &rect)
{
    const QPoint topLeft{rect.topLeft() - m_origin};
    const QPoint bottomRight{rect.bottomRight() - m_origin};

    auto floorDivide = [](int first, int second) -> int {
        int result{first / second};
        const int remainder{first % second};

        if (remainder != 0 && (first < 0) != (second < 0)) {
            result--;
        }

        return result;
    };

    const int cellMinX{std::max(floorDivide(topLeft.x(), m_cellSize.width()), m_cellMinBoundX)};
    const int cellMinY{std::max(floorDivide(topLeft.y(), m_cellSize.height()), m_cellMinBoundY)};
    const int cellMaxX{std::min(floorDivide(bottomRight.x(), m_cellSize.width()), m_cellMaxBoundX)};
    const int cellMaxY{std::min(floorDivide(bottomRight.y(), m_cellSize.height()), m_cellMaxBoundY)};

    const int totalRows{cellMaxX - cellMinX + 1};
    const int totalCols{cellMaxY - cellMinY + 1};
    const long long totalCells{1LL * totalRows * totalCols};

    int row = cellMinX;
    int col = cellMinY;

    if (totalCells > m_maxSize) {
        row = cellMinX + totalRows - floorDivide(m_maxSize - 1, totalCols) - 1;
        col = cellMinY + totalCols - (m_maxSize - 1) % totalCols - 1;
    }

    QList<std::shared_ptr<CacheCell>> out;

    while (row <= cellMaxX) {
        while (col <= cellMaxY) {
            out.push_back(cell(QPoint{row, col}));
            col++;
        }
        row++;
        col = cellMinY;
    }

    return out;
}

void CacheGrid::setBounds(const QRect &rect)
{
    auto floorDivide = [](int first, int second) -> int {
        int result{first / second};
        const int remainder{first % second};

        if (remainder != 0 && (first < 0) != (second < 0)) {
            result--;
        }

        return result;
    };

    const QPoint topLeft{rect.topLeft() - m_origin};
    const QPoint bottomRight{rect.bottomRight() - m_origin};
    m_cellMinBoundX = floorDivide(topLeft.x(), m_cellSize.width());
    m_cellMinBoundY = floorDivide(topLeft.y(), m_cellSize.height());
    m_cellMaxBoundX = floorDivide(bottomRight.x(), m_cellSize.width());
    m_cellMaxBoundY = floorDivide(bottomRight.y(), m_cellSize.height());
}

void CacheGrid::markDirty(const QRect &rect)
{
    // Cells outside the cache are already dirty when created. Do not allocate
    // or evict pixmaps just to invalidate a large object bounding box.
    for (const auto &cell : std::as_const(m_grid)) {
        if (cell->rect().intersects(rect)) {
            cell->setDirty(true);
        }
    }
}

std::shared_ptr<CacheCell> CacheGrid::cell(const QPoint &point)
{
    std::shared_ptr<CacheCell> cur{};
    const auto existing{m_grid.constFind(point)};
    if (existing == m_grid.constEnd() || !existing.value()) {
        std::shared_ptr<CacheCell> reusable;
        if (m_curSize == m_maxSize) {
            // deleting least recently used cell
            std::shared_ptr<CacheCell> temp{m_headCell->nextCell};
            m_headCell->nextCell = temp->nextCell;
            if (auto next = temp->nextCell.lock()) {
                next->prevCell = m_headCell;
            }
            m_grid.remove(temp->point());
            if (temp.use_count() == 1) {
                reusable = std::move(temp);
            }
            m_curSize--;
        }

        if (reusable) {
            cur = std::move(reusable);
            cur->m_point = point;
            cur->m_dirty = true;
            cur->m_hasContent = false;
        } else {
            cur = std::make_shared<CacheCell>(point, m_cellSize, m_origin);
        }
        m_grid.insert(point, cur);
        m_curSize++;
    } else {
        cur = existing.value();
        if (auto prev = cur->prevCell.lock()) {
            prev->nextCell = cur->nextCell;
        }
        if (auto next = cur->nextCell.lock()) {
            next->prevCell = cur->prevCell;
        }
    }
    cur->prevCell = m_tailCell->prevCell;
    cur->nextCell = m_tailCell;
    if (auto prev = m_tailCell->prevCell.lock()) {
        prev->nextCell = cur;
    }
    m_tailCell->prevCell = cur;

    return cur;
}

int CacheGrid::size() const
{
    return m_curSize;
}

void CacheGrid::setSize(int newSize)
{
    m_maxSize = newSize;
}

void CacheGrid::markAllDirty()
{
    for (const auto &cell : std::as_const(m_grid)) {
        cell->setDirty(true);
    }
}

const QSize &CacheGrid::cellSize() const
{
    return m_cellSize;
}

void CacheGrid::clear()
{
    m_headCell->nextCell = m_tailCell;
    m_tailCell->prevCell = m_headCell;
    m_grid.clear();
    m_curSize = 0;
}
