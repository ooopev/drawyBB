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

    auto advancedWidget = new QWidget(m_contentWidget);
    auto advancedLayout = new QVBoxLayout(advancedWidget);
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    advancedLayout->setSpacing(10);
    int advancedCount = 0;

    for (const Property::Type property : properties) {
        try {
            PropertyWidget *const widget{m_propertyManager->widget(property)};
            const bool advanced = property == Property::Type::Opacity || property == Property::Type::StrokeWidth
                                  || property == Property::Type::StrokeStyle || property == Property::Type::BackgroundStyle
                                  || property == Property::Type::StartArrowType
                                  || property == Property::Type::EndArrowType;
            auto section = new QWidget(advanced ? advancedWidget : m_contentWidget);
            auto sectionLayout = new QVBoxLayout(section);
            sectionLayout->setContentsMargins(0, 0, 0, 0);
            sectionLayout->setSpacing(3);
            sectionLayout->addWidget(new QLabel(widget->name(), section));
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
        moreButton->setText(i18n("More options"));
        moreButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        moreButton->setArrowType(m_advancedOpen ? Qt::UpArrow : Qt::DownArrow);
        moreButton->setAutoRaise(true);
        connect(moreButton, &QToolButton::clicked, this, [this, advancedWidget, moreButton] {
            m_advancedOpen = !m_advancedOpen;
            advancedWidget->setVisible(m_advancedOpen);
            moreButton->setArrowType(m_advancedOpen ? Qt::UpArrow : Qt::DownArrow);
            m_contentWidget->adjustSize();
            updateGeometry();
        });
        m_layout->addWidget(moreButton);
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
