// SPDX-FileCopyrightText: 2026 OpenAI
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "canvasrendertest.hpp"
#include "canvas/canvas.hpp"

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

#include "moc_canvasrendertest.cpp"
