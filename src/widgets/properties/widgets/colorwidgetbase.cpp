// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "colorwidgetbase.hpp"
#include "common/boardappearance.hpp"
#include "context/uicontext.hpp"
#include "drawyglobalconfig.h"
#include <KLocalizedString>
#include <KSeparator>
#include <QButtonGroup>
#include <QColor>
#include <QColorDialog>
#include <QVBoxLayout>
#include <QToolButton>
#include <QPainter>
#include <QVariantAnimation>
#include <QEnterEvent>
using namespace Qt::Literals::StringLiterals;

namespace
{
class ColorSwatchButton final : public QToolButton
{
public:
    explicit ColorSwatchButton(QWidget *parent) : QToolButton(parent)
    {
        setFixedSize(42, 40);
        setCursor(Qt::PointingHandCursor);
        m_hoverAnimation.setDuration(150);
        m_hoverAnimation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_hoverAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_hover = value.toReal();
            update();
        });
        m_selectionAnimation.setDuration(180);
        m_selectionAnimation.setEasingCurve(QEasingCurve::OutBack);
        connect(&m_selectionAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_selection = value.toReal();
            update();
        });
        connect(this, &QToolButton::toggled, this, [this](bool selected) {
            m_selectionAnimation.stop();
            m_selectionAnimation.setStartValue(m_selection);
            m_selectionAnimation.setEndValue(selected ? 1.0 : 0.0);
            m_selectionAnimation.start();
        });
        m_colorAnimation.setDuration(220);
        connect(&m_colorAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_displayColor = value.value<QColor>();
            update();
        });
    }

    void setColor(const QColor &color)
    {
        setProperty("color-value", color);
        m_colorAnimation.stop();
        if (!m_displayColor.isValid() || !isVisible()) {
            m_displayColor = color;
            update();
            return;
        }
        m_colorAnimation.setStartValue(m_displayColor);
        m_colorAnimation.setEndValue(color);
        m_colorAnimation.start();
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        animateHover(1.0);
        QToolButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        animateHover(0.0);
        QToolButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF center = rect().center();
        const qreal radius = 11.5 + 1.5 * m_hover + m_selection;
        p.setPen(QPen(QColor(255, 255, 255, 100), 1));
        p.setBrush(m_displayColor);
        p.drawEllipse(center, radius, radius);
        if (m_selection > 0.01 || m_hover > 0.01) {
            QColor ring = BoardAppearance::accent();
            ring.setAlphaF(qMin(1.0, 0.35 * m_hover + 0.9 * m_selection));
            p.setPen(QPen(ring, 1.5 + m_selection));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(center, radius + 3.0, radius + 3.0);
        }
    }

private:
    void animateHover(qreal target)
    {
        m_hoverAnimation.stop();
        m_hoverAnimation.setStartValue(m_hover);
        m_hoverAnimation.setEndValue(target);
        m_hoverAnimation.start();
    }

    QVariantAnimation m_hoverAnimation;
    QVariantAnimation m_selectionAnimation;
    QVariantAnimation m_colorAnimation;
    QColor m_displayColor;
    qreal m_hover{0};
    qreal m_selection{0};
};

QList<QColor> paletteColors()
{
    const bool isDark{UIContext::isDarkTheme()};
    const auto cfg{DrawyGlobalConfig::self()};

    return {isDark ? cfg->foregroundColorDark() : cfg->foregroundColorLight(),
            isDark ? cfg->firstColorDark() : cfg->firstColorLight(),
            isDark ? cfg->secondColorDark() : cfg->secondColorLight(),
            isDark ? cfg->thirdColorDark() : cfg->thirdColorLight(),
            isDark ? cfg->fourthColorDark() : cfg->fourthColorLight()};
}
}; // namespace

ColorWidgetBase::ColorWidgetBase(QWidget *parent)
    : PropertyWidget{parent}
{
    m_widget = new QWidget{parent};
    m_group = new QButtonGroup{m_widget};
}

void ColorWidgetBase::initialize()
{
    auto layout{new QVBoxLayout{m_widget}};
    layout->setContentsMargins({});
    layout->setAlignment(Qt::AlignTop);

    auto colorButtonVLayout = new QVBoxLayout;
    colorButtonVLayout->setContentsMargins({});
    colorButtonVLayout->setSpacing(8);
    layout->addLayout(colorButtonVLayout);

    const auto colors{paletteColors()};
    for (qsizetype pos = 0; pos < colors.size(); pos++) {
        const auto color{colors[pos]};

        auto btn{new ColorSwatchButton{m_widget}};
        btn->setCheckable(true);
        btn->setColor(color);
        colorButtonVLayout->addWidget(btn, 0, Qt::AlignHCenter);

        m_group->addButton(btn, static_cast<int>(pos));
    }

    auto separator = new KSeparator(Qt::Horizontal, m_widget);
    separator->setObjectName(u"separator"_s);
    layout->addWidget(separator);

    m_currentColorButton = new ColorSwatchButton{m_widget};
    m_currentColorButton->setObjectName(u"m_currentColorButton"_s);
    m_currentColorButton->setCheckable(false);
    m_currentColorButton->setToolTip(i18nc("@info:tooltip", "Select Custom Color"));

    connect(m_currentColorButton, &QToolButton::clicked, this, [this]() {
        const QColor col = QColorDialog::getColor(m_currentColorButton->property("color-value").value<QColor>(), m_widget);
        if (col.isValid()) {
            assignCurrentColor(col);
            Q_EMIT changed(value());
        }
    });

    layout->addWidget(m_currentColorButton, 0, Qt::AlignHCenter);

    connect(m_group, &QButtonGroup::idClicked, this, [this]() {
        const QColor selectedColor = m_group->checkedButton()->property("color-value").value<QColor>();
        assignCurrentColor(selectedColor);
        Q_EMIT changed(value());
    });

    m_group->buttons().at(0)->setChecked(true);
    assignCurrentColor(m_group->buttons().at(0)->property("color-value").value<QColor>());
    m_widget->hide();
}

void ColorWidgetBase::updateWidget()
{
    const auto colors{paletteColors()};

    for (qsizetype pos = 0; pos < colors.size(); pos++) {
        const auto btn{m_group->button(static_cast<int>(pos))};
        const auto color{colors[pos]};

        if (m_currentColorButton->property("color-value") == btn->property("color-value")) {
            assignCurrentColor(color);
        }

        btn->setCheckable(true);
        static_cast<ColorSwatchButton *>(btn)->setColor(color);
    }
}

void ColorWidgetBase::assignCurrentColor(const QColor &col)
{
    static_cast<ColorSwatchButton *>(m_currentColorButton)->setColor(col);
}

QString ColorWidgetBase::name() const
{
    return i18n("Color");
}

void ColorWidgetBase::setValue(const QVariant &val)
{
    assignCurrentColor(val.value<QColor>());
}

#include "moc_colorwidgetbase.cpp"
