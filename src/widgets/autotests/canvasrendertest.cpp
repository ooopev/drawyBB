// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "canvasrendertest.hpp"
#include "canvas/canvas.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "data-structures/cachegrid.hpp"

#include <QSignalSpy>
#include <QTest>

QTEST_MAIN(CanvasRenderTest)

void CanvasRenderTest::partialBackgroundMatchesFullBackground()
{
    Canvas canvas;
    const QPointF offset(12.5, 23.75);
    const QRegion region(QRect(37, 36, 105, 87));

    canvas.paintBoardBackground();
    canvas.paintBoardGrid(offset, 1.25);
    const QImage expected = canvas.canvasPixmap().toImage();

    canvas.paintCanvas([&](QPainter &painter) { painter.fillRect(region.boundingRect(), Qt::magenta); });
    canvas.paintBoardBackground(region);
    canvas.paintBoardGrid(offset, 1.25, region);

    QCOMPARE(canvas.canvasPixmap().toImage(), expected);
}

void CanvasRenderTest::emptyBoardDoesNotAllocateCellPixmaps()
{
    QWidget window;
    ApplicationContext context(&window);
    auto *rendering = context.renderingContext();
    QSignalSpy frames(rendering, &RenderingContext::canvasRendered);
    QVERIFY(frames.wait(1000));

    const auto cells = rendering->cacheGrid().queryCells(QRect(QPoint{}, rendering->canvas()->dimensions()));
    QVERIFY(!cells.isEmpty());
    for (const auto &cell : cells) {
        QVERIFY(!cell->hasPixmap());
    }

    auto *canvas = rendering->canvas();
    auto cell = rendering->cacheGrid().cell(QPoint(0, 0));
    cell->pixmap().fill(Qt::red);
    cell->setHasContent(true);
    cell->setDirty(false);

    rendering->compositionCompleted(QPointF(-1, -1), rendering->zoomFactor(), canvas->dimensions(), false);
    rendering->markForRender();
    QVERIFY(frames.wait(1000));
    QCOMPARE(canvas->canvasPixmap().toImage().pixelColor(100, 100), QColor(Qt::red));
}

void CanvasRenderTest::partialOverlayPreservesPixelsOutsideDamage()
{
    Canvas canvas;
    canvas.paintOverlay([](QPainter &painter) {
        painter.fillRect(QRect(10, 10, 20, 20), Qt::red);
        painter.fillRect(QRect(100, 100, 20, 20), Qt::blue);
    });
    canvas.paintOverlayRegion(QRect(10, 10, 20, 20), [](QPainter &painter) {
        painter.fillRect(QRect(10, 10, 20, 20), Qt::green);
    });

    const QImage image = canvas.overlayPixmap().toImage();
    QCOMPARE(image.pixelColor(15, 15), QColor(Qt::green));
    QCOMPARE(image.pixelColor(105, 105), QColor(Qt::blue));
}

#include "moc_canvasrendertest.cpp"
