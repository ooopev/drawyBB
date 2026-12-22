// SPDX-FileCopyrightText: 2026 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "frame.hpp"
#include "common/boardappearance.hpp"
#include <QEvent>
#include <QPainter>
#include <QStyle>
#include <QEnterEvent>

using namespace Qt::Literals::StringLiterals;
Frame::Frame(QWidget *parent)
    : QFrame(parent)
{
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
    setFrameShape(QFrame::NoFrame);
    setAutoFillBackground(false);

    setAttribute(Qt::WA_Hover, true);
    setFocusPolicy(Qt::StrongFocus);
    m_hoverAnimation.setDuration(190);
    m_hoverAnimation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_hoverAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_hoverAmount = value.toReal();
        update();
    });
}

void Frame::enterEvent(QEnterEvent *event)
{
    m_hoverAnimation.stop();
    m_hoverAnimation.setStartValue(m_hoverAmount);
    m_hoverAnimation.setEndValue(1.0);
    m_hoverAnimation.start();
    QFrame::enterEvent(event);
}

void Frame::leaveEvent(QEvent *event)
{
    m_hoverAnimation.stop();
    m_hoverAnimation.setStartValue(m_hoverAmount);
    m_hoverAnimation.setEndValue(0.0);
    m_hoverAnimation.start();
    QFrame::leaveEvent(event);
}

void Frame::paintEvent([[maybe_unused]] QPaintEvent *event)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QPalette pal = palette();

    const QColor background = pal.color(QPalette::Window);
    const bool isLightBackground = background.lightnessF() > 0.5;
    const QColor borderColor = isLightBackground ? pal.color(QPalette::Dark) : pal.color(QPalette::Light);

    const int radius = style()->pixelMetric(QStyle::PM_ToolBarItemMargin, nullptr, this);

    QRectF r = rect();

    // High-DPI 1-physical-pixel border
    const qreal dpr = devicePixelRatioF();
    const qreal penWidth = 1.0 / dpr;

    r.adjust(penWidth / 2.0, penWidth / 2.0, -penWidth / 2.0, -penWidth / 2.0);

    // Background
    p.setPen(Qt::NoPen);
    p.setBrush(background);
    p.drawRoundedRect(r, radius, radius);

    if (m_hoverAmount > 0) {
        QColor glow = BoardAppearance::accent();
        glow.setAlphaF(0.045 * m_hoverAmount);
        p.setBrush(glow);
        p.drawRoundedRect(r, radius, radius);
    }

    // Border
    QColor animatedBorder = borderColor;
    const QColor accent = BoardAppearance::accent();
    animatedBorder.setRedF(borderColor.redF() * (1 - m_hoverAmount * 0.6) + accent.redF() * m_hoverAmount * 0.6);
    animatedBorder.setGreenF(borderColor.greenF() * (1 - m_hoverAmount * 0.6) + accent.greenF() * m_hoverAmount * 0.6);
    animatedBorder.setBlueF(borderColor.blueF() * (1 - m_hoverAmount * 0.6) + accent.blueF() * m_hoverAmount * 0.6);
    QPen pen(animatedBorder);
    pen.setWidthF(penWidth);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r, radius, radius);
}

void Frame::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        update();
    }

    QFrame::changeEvent(event);
}
#include "moc_frame.cpp"
