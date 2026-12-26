// SPDX-FileCopyrightText: 2026 Codex <codex@localhost>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "controllertest.hpp"

#include "canvas/canvas.hpp"
#include "components/toolbar.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "controller/controller.hpp"
#include "window/window.hpp"
#include <KActionCollection>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QTest>

void ControllerTest::handToolStartsDragAfterRecentClick()
{
    MainWindow window({});
    auto *context = window.findChild<ApplicationContext *>();
    auto *controller = window.findChild<Controller *>();
    auto *toolbar = window.findChild<ToolBar *>();
    QVERIFY(context);
    QVERIFY(controller);
    QVERIFY(toolbar);
    const int refreshRate = qRound(context->renderingContext()->canvas()->screen()->refreshRate());
    if (refreshRate > 0) {
        QCOMPARE(context->renderingContext()->fps(), refreshRate);
    }

    const QPointF pos(100, 100);
    QMouseEvent firstPress(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    controller->mousePressed(&firstPress);
    QMouseEvent firstRelease(QEvent::MouseButtonRelease, pos, pos, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    controller->mouseReleased(&firstRelease);

    toolbar->changeTool(Tool::Type::Move);
    QMouseEvent secondPress(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    controller->mousePressed(&secondPress);
    QCOMPARE(context->renderingContext()->canvas()->cursor().shape(), Qt::ClosedHandCursor);

    auto *actions = window.findChild<KActionCollection *>();
    QVERIFY(actions);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    toolbar->changeTool(Tool::Type::Selection);
    QVERIFY(toolbar->isVisible());
    auto *nextTool = actions->action(QStringLiteral("next_tool"));
    QVERIFY(nextTool);
    QVERIFY(window.actions().contains(nextTool));
    nextTool->trigger();
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
    toolbar->changeTool(Tool::Type::Selection);

    auto *canvas = context->renderingContext()->canvas();
    canvas->setFocus();
    QTest::keyClick(canvas, Qt::Key_P);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
    toolbar->changeTool(Tool::Type::Selection);
    QTest::keyClick(canvas, Qt::Key_BracketRight);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
    QTest::keyClick(canvas, Qt::Key_BracketLeft);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Selection);
    QTest::keyClick(canvas, static_cast<Qt::Key>(u'Ъ'));
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
    QTest::keyClick(canvas, static_cast<Qt::Key>(u'Х'));
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Selection);

    QKeyEvent tabletRight(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QStringLiteral("ъ"));
    controller->keyPressed(&tabletRight);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
    QKeyEvent tabletLeft(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QStringLiteral("х"));
    controller->keyPressed(&tabletLeft);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Selection);

    if (QGuiApplication::platformName() == QStringLiteral("xcb")) {
        QKeyEvent physicalRight(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, 35, 0, 0);
        controller->keyPressed(&physicalRight);
        QCOMPARE(toolbar->curTool().type(), Tool::Type::Freeform);
        QKeyEvent physicalLeft(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, 34, 0, 0);
        controller->keyPressed(&physicalLeft);
        QCOMPARE(toolbar->curTool().type(), Tool::Type::Selection);
    }

    toolbar->changeTool(Tool::Type::Freeform);
    QTest::keyPress(canvas, Qt::Key_Space);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Move);
    QTest::keyClick(canvas, Qt::Key_BracketRight);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Image);
    QTest::keyRelease(canvas, Qt::Key_Space);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Image);

    toolbar->changeTool(Tool::Type::Freeform);
    QTest::keyPress(canvas, Qt::Key_Space);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Move);
    QTest::keyClick(canvas, static_cast<Qt::Key>(u'Х'));
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Text);
    QTest::keyRelease(canvas, Qt::Key_Space);
    QCOMPARE(toolbar->curTool().type(), Tool::Type::Text);
}

QTEST_MAIN(ControllerTest)

#include "moc_controllertest.cpp"
