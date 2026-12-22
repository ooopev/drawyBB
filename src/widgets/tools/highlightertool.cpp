// SPDX-License-Identifier: GPL-3.0-or-later
#include "highlightertool.hpp"
#include "context/applicationcontext.hpp"
#include "item/freeform.hpp"
#include "properties/property.hpp"
#include <algorithm>
void HighlighterTool::mousePressed(ApplicationContext *context)
{
    FreeformTool::mousePressed(context);
    if (m_currentItem) {
        const int width = m_currentItem->property(Property::Type::StrokeWidth).value<int>();
        m_currentItem->setProperty(Property::Type::StrokeWidth, Property{std::max(width, 12), Property::Type::StrokeWidth});
        m_currentItem->setProperty(Property::Type::Opacity, Property{90, Property::Type::Opacity});
    }
}
QString HighlighterTool::icon() const
{
    return QStringLiteral("draw-highlight");
}
