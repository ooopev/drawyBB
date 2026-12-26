// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orderedlist.hpp"

#include "drawy_debug.h"

namespace
{
constexpr int normalizeZIndexStep = 1024;
}

OrderedList::~OrderedList()
{
    qCDebug(DRAWY_LOG) << "Object deleted: OrderedList";
}

void OrderedList::clear()
{
    m_itemIterMap.clear();
    m_itemList.clear();
    m_zIndex.clear();
}

bool OrderedList::hasItem(const ItemPtr &item) const
{
    // The three containers are always modified together, so one lookup is enough
    return m_zIndex.find(item) != m_zIndex.end();
}

int &OrderedList::zReference(const ItemPtr &item)
{
    return m_zIndex.try_emplace(item, 0).first->second;
}

void OrderedList::insert(const ItemPtr &item)
{
    // item already exists
    if (hasItem(item)) {
        return;
    }

    int zItemIndex{0};
    if (!m_itemList.empty()) {
        zItemIndex = m_zIndex.find(m_itemList.back())->second + 1;
    }

    qCDebug(DRAWY_LOG) << "Inserting item with index: " << zItemIndex;
    m_zIndex.emplace(item, zItemIndex);
    m_itemList.push_back(item);
    m_itemIterMap.emplace(item, std::prev(m_itemList.end()));
}

void OrderedList::remove(const ItemPtr &item)
{
    // item already deleted
    const auto iteratorEntry{m_itemIterMap.find(item)};
    if (iteratorEntry == m_itemIterMap.end()) {
        return;
    }

    qCDebug(DRAWY_LOG) << "Erasing item from list";
    m_itemList.erase(iteratorEntry->second);
    m_itemIterMap.erase(iteratorEntry);
    m_zIndex.erase(item);
}

void OrderedList::bringForward(const ItemPtr &item)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return;
    }

    // if this is the last element, no need to bring it to the front
    if (iterator == std::prev(m_itemList.end())) {
        return;
    }

    // swap with next
    const auto nextIterator{std::next(iterator)};
    m_itemList.splice(iterator, m_itemList, nextIterator);

    int &itemZ{zReference(item)};
    int &nextZ{zReference(*nextIterator)};
    std::swap(itemZ, nextZ);
}

void OrderedList::sendBackward(const ItemPtr &item)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return;
    }

    // if this is the first element, no need to send it to the back
    if (iterator == m_itemList.begin()) {
        return;
    }

    // swap with previous
    const auto prevIterator{std::prev(iterator)};
    m_itemList.splice(prevIterator, m_itemList, iterator);

    int &itemZ{zReference(item)};
    int &prevZ{zReference(*prevIterator)};
    std::swap(itemZ, prevZ);
}

void OrderedList::sendToBack(const ItemPtr &item)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end() || iterator == m_itemList.begin()) {
        return;
    }

    const auto firstIterator{m_itemList.cbegin()};
    m_itemList.splice(m_itemList.cbegin(), m_itemList, iterator);
    zReference(item) = zReference(*firstIterator) - 1;
}

void OrderedList::bringToFront(const ItemPtr &item)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return;
    }

    const auto lastIterator{std::prev(m_itemList.end())};
    if (iterator == lastIterator) {
        return;
    }

    m_itemList.splice(m_itemList.end(), m_itemList, iterator);
    zReference(item) = zReference(*lastIterator) + 1;
}

int OrderedList::zIndex(const ItemPtr &item) const
{
    const auto entry{m_zIndex.find(item)};
    if (entry == m_zIndex.end()) {
        qCWarning(DRAWY_LOG) << "Item was not found in the iterator map";
        return -1;
    }
    return entry->second;
}

OrderedList::Position OrderedList::position(const ItemPtr &item) const
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return {};
    }

    Position position;
    if (iterator != m_itemList.begin()) {
        position.previousItem = *std::prev(iterator);
    }

    const auto nextIterator{std::next(iterator)};
    if (nextIterator != m_itemList.end()) {
        position.nextItem = *nextIterator;
    }

    return position;
}

void OrderedList::restorePosition(const ItemPtr &item, const Position &position)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return;
    }

    Iterator targetIterator{m_itemList.cend()};
    const auto &previousItem{position.previousItem};
    const auto &nextItem{position.nextItem};

    if (previousItem && previousItem != item && hasItem(previousItem)) {
        targetIterator = std::next(m_itemIterMap.find(previousItem)->second);
    } else if (nextItem && nextItem != item && hasItem(nextItem)) {
        targetIterator = m_itemIterMap.find(nextItem)->second;
    } else if (!previousItem) {
        targetIterator = m_itemList.cbegin();
    } else {
        qCWarning(DRAWY_LOG) << "Unable to restore item position using "
                                "previous/next anchors, falling back to list end";
        targetIterator = m_itemList.end();
    }

    if (targetIterator != iterator && std::next(iterator) != targetIterator) {
        m_itemList.splice(targetIterator, m_itemList, iterator);
    }

    updateZIndexFromNeighbors(item);
}

std::list<OrderedList::ItemPtr> OrderedList::itemList() const
{
    return m_itemList;
}

bool OrderedList::canMoveBackwards(const ItemPtr &item) const
{
    if (m_itemList.empty()) {
        return false;
    }
    return m_itemList.front() != item;
}

bool OrderedList::canMoveForwards(const ItemPtr &item) const
{
    if (m_itemList.empty()) {
        return false;
    }
    return m_itemList.back() != item;
}

void OrderedList::normalizeZIndexes()
{
    int index = 0;
    for (const auto &currentItem : m_itemList) {
        zReference(currentItem) = index;
        index += normalizeZIndexStep;
    }
}

void OrderedList::updateZIndexFromNeighbors(const ItemPtr &item)
{
    const auto iterator{iteratorOf(item)};
    if (iterator == m_itemList.end()) {
        return;
    }

    const bool hasPrevious = iterator != m_itemList.begin();
    const auto nextIterator{std::next(iterator)};
    const bool hasNext = nextIterator != m_itemList.end();

    if (!hasPrevious && !hasNext) {
        zReference(item) = 0;
        return;
    }

    if (!hasPrevious) {
        zReference(item) = zReference(*nextIterator) - 1;
        return;
    }

    const auto previousIterator{std::prev(iterator)};
    if (!hasNext) {
        zReference(item) = zReference(*previousIterator) + 1;
        return;
    }

    if (zReference(*nextIterator) - zReference(*previousIterator) <= 1) {
        normalizeZIndexes();
    }

    const int previousZIndex{zReference(*std::prev(iterator))};
    const int nextZIndex{zReference(*std::next(iterator))};
    zReference(item) = previousZIndex + (nextZIndex - previousZIndex) / 2;
}

OrderedList::Iterator OrderedList::iteratorOf(const ItemPtr &item) const
{
    const auto entry{m_itemIterMap.find(item)};
    if (entry == m_itemIterMap.end()) {
        qCWarning(DRAWY_LOG) << "Item was not found in the iterator map";
        return m_itemList.end();
    }
    return entry->second;
}
