// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "freeformtool.hpp"
class HighlighterTool : public FreeformTool
{
public:
    explicit HighlighterTool(ApplicationContext *context)
        : FreeformTool(context)
    {
    }
    void mousePressed(ApplicationContext *context) override;
    QString icon() const override;
    Tool::Type type() const override
    {
        return Tool::Type::Highlighter;
    }
};
