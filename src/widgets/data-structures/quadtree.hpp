// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QPainter>
#include <QRectF>
#include <QSet>
#include <QVarLengthArray>
#include <memory>

#include "item/item.hpp"
#include "item/itemutils.hpp"
#include "libdrawywidgets_private_export.h"
#include "orderedlist.hpp"

/*
 * A QuadTree is a tree data structure which divides the space,
 * or in our case, the canvas, into 4 regions recursively.
 * It will be useful here to detect collisions with existing items
 * And redraw only the items necessary which improves performance.
 */
/*
 * NOTE: This is tightly coupled with the OrderedList data structure present in
 * the same directory and the Item class present in the `item` directory.
 */
class LIBDRAWYWIDGETS_TESTS_EXPORT QuadTree
{
public:
    using ItemPtr = std::shared_ptr<Item>;
    using ZorderPosition = ItemOrderPosition<ItemPtr>;

private:
    QList<ItemPtr> m_items;
    QRectF m_boundingBox{};
    int m_capacity{};
    std::unique_ptr<QuadTree> m_topLeft{nullptr};
    std::unique_ptr<QuadTree> m_topRight{nullptr};
    std::unique_ptr<QuadTree> m_bottomRight{nullptr};
    std::unique_ptr<QuadTree> m_bottomLeft{nullptr};
    std::shared_ptr<OrderedList> m_orderedList{nullptr};

public:
    QuadTree(QRectF region, int capacity);
    QuadTree(QRectF region, int capacity, std::shared_ptr<OrderedList> orderedList);

    ~QuadTree();

    [[nodiscard]] int size() const;
    void insertItem(const ItemPtr &item, bool updateOrder = true);
    void deleteItem(const ItemPtr &item, bool updateOrder = true);
    void deleteItems(const QRectF &boundingBox);

    void reorder(QList<ItemPtr> &items) const;

    [[nodiscard]] QList<ItemPtr> getAllItems(bool excludeLocked = false) const;
    void clear();

    template<typename Shape, typename QueryCondition>
    QList<ItemPtr> queryItems(const Shape &shape, QueryCondition condition) const;

    template<typename Shape>
    QList<ItemPtr> queryItems(const Shape &shape) const;

    // One traversal for many rectangles. The result at index i holds the items
    // whose bounding box intersects rects[i], in z-order.
    [[nodiscard]] QList<QList<ItemPtr>> queryItemsPerRect(const QList<QRectF> &rects) const;

    void draw(QPainter &painter, const QPointF &offset) const;
    [[nodiscard]] const QRectF &boundingBox() const;

    void changeZorder(ItemUtils::ZorderMove move, const ItemPtr &item);
    [[nodiscard]] int zIndex(const ItemPtr &item) const;
    [[nodiscard]] ZorderPosition zorderPosition(const ItemPtr &item) const;
    void restoreZorderPosition(const ItemPtr &item, const ZorderPosition &position);

    [[nodiscard]] bool canMoveBackwards(const ItemPtr &item) const;
    [[nodiscard]] bool canMoveForwards(const ItemPtr &item) const;

private:
    bool insert(const ItemPtr &item, const QRectF &itemBox, bool updateOrder);
    void deleteFromNode(const ItemPtr &item, const QRectF &itemBox, bool updateOrder);

    template<typename Shape, typename QueryCondition>
    void query(const Shape &shape, QueryCondition condition, QList<ItemPtr> &out) const;

    // Only the rectangle indices in candidates can still match this node
    void queryRects(const QList<QRectF> &rects, const QVarLengthArray<int, 64> &candidates, QList<QList<ItemPtr>> &out) const;

    void subdivide();
    void expand(const QPointF &point);

    void collectItems(bool excludeLocked, QSet<ItemPtr> &seen, QList<ItemPtr> &out) const;
    // Sorts items by z-index with one z lookup per item instead of two per comparison
    static void sortByZOrder(QList<ItemPtr> &items, const OrderedList &orderedList);
};

#include "quadtree.ipp"
