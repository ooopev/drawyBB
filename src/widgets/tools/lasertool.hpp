// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tool.hpp"
#include <QTimer>
#include <QVector>

class LaserTool : public Tool
{
public:
    explicit LaserTool(ApplicationContext *context);
    ~LaserTool() override = default;

    void mousePressed(ApplicationContext *context) override;
    void mouseMoved(ApplicationContext *context) override;
    void mouseReleased(ApplicationContext *context) override;
    void leave(ApplicationContext *context) override;
    void cleanup() override;
    [[nodiscard]] Type type() const override;
    [[nodiscard]] QString icon() const override;
    [[nodiscard]] bool useCustomIcon() const override;

private:
    struct Sample {
        QPointF point;
        qint64 time;
    };
    void redraw();
    QVector<Sample> m_points;
    QTimer m_timer;
    bool m_drawing{false};
};
