// SPDX-FileCopyrightText: 2026 Codex <codex@localhost>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "toolbartest.hpp"

#include "components/toolbar.hpp"
#include <QAbstractButton>
#include <QButtonGroup>
#include <QTest>

class TestTool : public Tool
{
public:
    explicit TestTool(Type type)
        : Tool(nullptr)
        , m_type(type)
    {
    }

    Type type() const override { return m_type; }
    QString icon() const override { return {}; }

private:
    Type m_type;
};

void ToolBarTest::navigatesInVisualOrder()
{
    ToolBar bar;
    for (auto type : {Tool::Type::Selection, Tool::Type::Freeform, Tool::Type::Diamond}) {
        bar.addTool(std::make_shared<TestTool>(type), type, {});
    }
    bar.addImageTool(std::make_shared<TestTool>(Tool::Type::Image));
    bar.addTool(std::make_shared<TestTool>(Tool::Type::Laser), Tool::Type::Laser, {});
    bar.addToolLockButton();
    bar.show();

    QCOMPARE(bar.curTool().type(), Tool::Type::Selection);
    bar.selectPreviousTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Selection);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Freeform);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Diamond);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Image);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Laser);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Laser);

    auto *buttons = bar.findChild<QButtonGroup *>();
    QVERIFY(buttons);
    buttons->button(static_cast<int>(Tool::Type::Image))->hide();
    bar.changeTool(Tool::Type::Diamond);
    bar.selectNextTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Laser);
    bar.selectPreviousTool();
    QCOMPARE(bar.curTool().type(), Tool::Type::Diamond);
}

QTEST_MAIN(ToolBarTest)

#include "moc_toolbartest.cpp"
