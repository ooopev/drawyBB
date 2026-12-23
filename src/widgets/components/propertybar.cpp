// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "propertybar.hpp"

#include <QLabel>
#include <QScrollArea>
#include <QStyle>
#include <QToolButton>
#include <KLocalizedString>
#include <utility>

#include "context/applicationcontext.hpp"
#include "context/selectioncontext.hpp"
#include "context/uicontext.hpp"
#include "item/item.hpp"
#include "properties/widgets/propertymanager.hpp"
#include "properties/widgets/propertywidget.hpp"
#include "toolbar.hpp"
#include "tools/tool.hpp"
using namespace Qt::Literals::StringLiterals;

PropertyBar::PropertyBar(ApplicationContext *context, QWidget *parent)
    : Frame{parent}
    , m_contentWidget{new QWidget(this)}
    , m_layout{new QVBoxLayout(m_contentWidget)}
    , m_context{context}
{
    const int margins{style()->pixelMetric(QStyle::PM_ToolBarItemMargin) * 2};
    m_layout->setContentsMargins(margins, margins, margins, margins);

    m_layout->setAlignment(Qt::AlignTop);
    m_layout->setSpacing(10);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidget(m_contentWidget);

    m_scrollArea->setWidgetResizable(false);

    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    m_scrollArea->setFrameShape(QFrame::NoFrame);

    auto mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(m_scrollArea);
}

QSize PropertyBar::sizeHint() const
{
    QSize size = m_contentWidget->sizeHint();
    if (m_compactPalette && !m_advancedOpen) {
        return {58, size.height() + 6};
    }
    const int availableWidth = parentWidget() ? parentWidget()->width() : 900;
    const int availableHeight = parentWidget() ? parentWidget()->height() : 800;
    size.setWidth(qMin(size.width() + 20, qMin(340, qMax(260, qRound(availableWidth * 0.42)))));
    size.setHeight(qMin(size.height() + 12, qMax(220, qRound(availableHeight * 0.68))));
    return size;
}

void PropertyBar::setPropertyManager(PropertyManager *manager)
{
    m_propertyManager = manager;
}

void PropertyBar::updateToolProperties()
{
    updateProperties(m_context->uiContext()->toolBar()->curTool());
}

void PropertyBar::updateProperties(Tool &tool)
{
    if (m_updateInProgress) {
        return;
    }

    m_updateInProgress = true;

    hide();

    for (QWidget *control : std::as_const(m_activeControls)) {
        control->hide();
        control->setParent(nullptr);
    }
    m_activeControls.clear();

    // Remove old sections while keeping reusable property controls alive.
    const QLayoutItem *curItem = nullptr;
    while ((curItem = m_layout->takeAt(0)) != nullptr) {
        QWidget *widget = curItem->widget();
        if (widget) {
            widget->deleteLater();
        }
        delete curItem;
    }

    QList<Property::Type> properties{tool.properties()};

    std::sort(properties.begin(), properties.end(), [](const auto first, const auto second) -> bool {
        return Property::propertyPriority(first) < Property::propertyPriority(second);
    });

    const auto isAdvancedProperty = [](Property::Type property) {
        return property == Property::Type::Opacity || property == Property::Type::StrokeWidth || property == Property::Type::StrokeStyle
               || property == Property::Type::BackgroundStyle || property == Property::Type::StartArrowType
               || property == Property::Type::EndArrowType;
    };
    QList<Property::Type> basicProperties;
    for (const Property::Type property : std::as_const(properties)) {
        if (!isAdvancedProperty(property)) basicProperties.append(property);
    }
    m_compactPalette = basicProperties.size() == 1
                       && (basicProperties.first() == Property::Type::StrokeColor || basicProperties.first() == Property::Type::BackgroundColor);
    if (m_compactPalette && !m_advancedOpen) {
        setFixedWidth(58);
    } else {
        setMinimumWidth(0);
        setMaximumWidth(QWIDGETSIZE_MAX);
    }
    const int margins = style()->pixelMetric(QStyle::PM_ToolBarItemMargin) * 2;
    m_layout->setContentsMargins(m_compactPalette ? 5 : margins, m_compactPalette ? 6 : margins, m_compactPalette ? 5 : margins,
                                 m_compactPalette ? 6 : margins);
    m_layout->setSpacing(m_compactPalette ? 4 : 10);

    auto advancedWidget = new QWidget(m_contentWidget);
    auto advancedLayout = new QVBoxLayout(advancedWidget);
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    advancedLayout->setSpacing(10);
    int advancedCount = 0;

    for (const Property::Type property : properties) {
        try {
            PropertyWidget *const widget{m_propertyManager->widget(property)};
            const bool advanced = isAdvancedProperty(property);
            auto section = new QWidget(advanced ? advancedWidget : m_contentWidget);
            auto sectionLayout = new QVBoxLayout(section);
            sectionLayout->setContentsMargins(0, 0, 0, 0);
            sectionLayout->setSpacing(3);
            if (!m_compactPalette || advanced) {
                sectionLayout->addWidget(new QLabel(widget->name(), section));
            } else {
                section->setToolTip(widget->name());
            }
            sectionLayout->addWidget(widget->widget());
            m_activeControls.append(widget->widget());
            if (advanced) {
                advancedLayout->addWidget(section);
                ++advancedCount;
            } else {
                m_layout->addWidget(section);
            }
            widget->widget()->show();
            assignPropertyValue(property, widget);
        } catch (const std::logic_error &) { // NOLINT(bugprone-empty-catch)
            // ignore since the item does not support this property
        }
    }

    if (advancedCount > 0) {
        auto moreButton = new QToolButton(m_contentWidget);
        moreButton->setText(m_compactPalette ? QString{} : i18n("More options"));
        moreButton->setToolTip(i18n("More options"));
        moreButton->setToolButtonStyle(m_compactPalette ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        moreButton->setArrowType(m_advancedOpen ? Qt::UpArrow : Qt::DownArrow);
        moreButton->setAutoRaise(true);
        if (m_compactPalette) moreButton->setFixedWidth(38);
        connect(moreButton, &QToolButton::clicked, this, [this, advancedWidget, moreButton] {
            m_advancedOpen = !m_advancedOpen;
            if (m_compactPalette && !m_advancedOpen) {
                setFixedWidth(58);
            } else {
                setMinimumWidth(0);
                setMaximumWidth(QWIDGETSIZE_MAX);
            }
            advancedWidget->setVisible(m_advancedOpen);
            moreButton->setArrowType(m_advancedOpen ? Qt::UpArrow : Qt::DownArrow);
            m_contentWidget->adjustSize();
            updateGeometry();
        });
        m_layout->addWidget(moreButton, 0, m_compactPalette ? Qt::AlignHCenter : Qt::Alignment{});
        m_layout->addWidget(advancedWidget);
        advancedWidget->setVisible(m_advancedOpen);
    } else {
        delete advancedWidget;
    }

    if (properties.empty()) {
        hide();
    } else {
        show();
    }

    update();
    m_contentWidget->adjustSize();
    updateGeometry();

    m_updateInProgress = false;
}

void PropertyBar::assignPropertyValue(Property::Type property, PropertyWidget *widget)
{
    const auto &selectedItems{m_context->selectionContext()->selectedItems()};
    QVariant propertyValue;
    for (const auto &item : selectedItems) {
        if (item->hasProperty(property)) {
            if (propertyValue.isValid() && (propertyValue != item->property(property).variant())) {
                return;
            }
            propertyValue = item->property(property).variant();
        }
    }

    if (propertyValue.isValid()) {
        widget->setValue(propertyValue);
    }
}

#include "moc_propertybar.cpp"
