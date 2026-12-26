// SPDX-FileCopyrightText: 2026 Codex <codex@localhost>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "controllertest.hpp"

#include "canvas/canvas.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "controller/controller.hpp"
#include <QMouseEvent>
#include <QTest>

void ControllerTest::handToolStartsDragAfterRecentClick()
{
    QWidget window;
    ApplicationContext context(&window);
    Controller controller(&context);
    auto *toolbar = window.findChild<ToolBar *>();
    QVERIFY(toolbar);

    const QPointF pos(100, 100);
    QMouseEvent firstPress(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    controller.mousePressed(&firstPress);
    QMouseEvent firstRelease(QEvent::MouseButtonRelease, pos, pos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    controller.mouseReleased(&firstRelease);

    toolbar->changeTool(Tool::Type::Move);
    QMouseEvent secondPress(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    controller.mousePressed(&secondPress);
    QCOMPARE(context.renderingContext()->canvas()->cursor().shape(), Qt::ClosedHandCursor);
}

QTEST_MAIN(ControllerTest)

#include "moc_controllertest.cpp"
