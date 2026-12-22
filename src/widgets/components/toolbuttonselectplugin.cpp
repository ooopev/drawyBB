/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "toolbuttonselectplugin.hpp"
#include "flowlayout.hpp"
#include "iconmanager/iconmanager.hpp"
#include "pluginform/pluginformmanager.hpp"
#include "item/polygon.hpp"
#include <QPainter>
#include <KLocalizedString>
#include <KSeparator>
#include <QLabel>
#include <QMenu>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

namespace
{

QLabel *createPluginHeaderLabel(const QString &title, QWidget *parent)
{
    auto label = new QLabel(title, parent);
    QFont font = label->font();
    font.setBold(true);
    font.setItalic(true);
    label->setFont(font);
    return label;
}

QToolButton *createPluginToolButton(const PluginForm::PluginFormInfo &item, int iconSize, QWidget *parent)
{
    auto toolButton = new QToolButton(parent);
    toolButton->setFocusPolicy(Qt::NoFocus);
    toolButton->setToolTip(item.toolTip);
    toolButton->setAutoRaise(true);
    toolButton->setIconSize(QSize{iconSize, iconSize});

    if (item.pluginName == u"physicsforms"_s) {
        toolButton->setIcon(physicsShapeIcon(item, iconSize, toolButton->palette()));
    } else if (item.useCustomIcon) {
        IconManager::instance().setIcon(toolButton, item.iconName);
    } else {
        toolButton->setIcon(QIcon::fromTheme(item.iconName));
    }

    return toolButton;
}

}

QIcon physicsShapeIcon(const PluginForm::PluginFormInfo &item, int iconSize, const QPalette &palette)
{
    if (item.pluginName != u"physicsforms"_s) {
        return {};
    }
    auto shape = std::dynamic_pointer_cast<PolygonItem>(PluginFormManager::self()->createItem(item.pluginName, item.name));
    if (!shape) {
        return {};
    }

    QPixmap preview(iconSize, iconSize);
    preview.fill(Qt::transparent);
    const qreal margin = std::max(3, iconSize / 9);
    shape->initPoints(QPointF(margin, margin));
    shape->setEnd(QPointF(iconSize - margin, iconSize - margin));
    shape->setProperty(Property::Type::StrokeWidth, Property{2, Property::Type::StrokeWidth});
    shape->setProperty(Property::Type::StrokeColor, Property{palette.color(QPalette::ButtonText), Property::Type::StrokeColor});
    QPainter painter(&preview);
    painter.setRenderHint(QPainter::Antialiasing);
    shape->draw(painter, QPointF(0, 0));
    return QIcon(preview);
}

ToolButtonSelectPlugin::ToolButtonSelectPlugin(const QString &pluginName, QWidget *parent)
    : QToolButton(parent)
    , m_pluginName(pluginName)
{
    setFocusPolicy(Qt::NoFocus);
    setAutoRaise(true);
    setCheckable(false);
    setPopupMode(QToolButton::InstantPopup);

    const int iconSize = style()->pixelMetric(QStyle::PM_ToolBarIconSize);
    setIconSize(QSize{iconSize, iconSize});
    setIcon(QIcon::fromTheme(m_pluginName == u"physicsforms"_s ? u"applications-science"_s : u"expand"_s));
    setToolTip(m_pluginName == u"physicsforms"_s ? i18n("Physics shapes") : i18nc("@info:tooltip", "More Tools"));

    setPopupMode(QToolButton::InstantPopup);
    fillMenu();

    setVisible(!PluginFormManager::self()->isEmpty());
}

ToolButtonSelectPlugin::~ToolButtonSelectPlugin() = default;

void ToolButtonSelectPlugin::fillMenu()
{
    auto menu = new QMenu(this);
    auto pluginCustomWidget = new QWidget(menu);
    auto pluginCustomLayout = new QVBoxLayout(pluginCustomWidget);

    const int iconSize = m_pluginName == u"physicsforms"_s ? 36 : style()->pixelMetric(QStyle::PM_ToolBarIconSize);
    const auto pluginList = PluginFormManager::self()->pluginsList();

    for (const auto &plugin : pluginList) {
        if (plugin->pluginName() != m_pluginName) {
            continue;
        }
        pluginCustomLayout->addWidget(createPluginHeaderLabel(plugin->title(), pluginCustomWidget));
        pluginCustomLayout->addWidget(new KSeparator(pluginCustomWidget));

        auto flowLayout = new FlowLayout;
        pluginCustomLayout->addLayout(flowLayout);

        const auto &info = plugin->pluginFormInfos();
        if (m_pluginName == u"physicsforms"_s && !info.isEmpty()) {
            setIcon(physicsShapeIcon(info.first(), this->iconSize().width(), palette()));
        }
        for (const auto &item : std::as_const(info)) {
            auto toolButton = createPluginToolButton(item, iconSize, pluginCustomWidget);

            connect(toolButton, &QToolButton::clicked, this, [this, item, menu]() {
                if (m_pluginName == u"physicsforms"_s) {
                    setIcon(physicsShapeIcon(item, this->iconSize().width(), palette()));
                }
                Q_EMIT toolActivated(item);
                menu->close();
            });

            flowLayout->addWidget(toolButton);
        }
    }

    auto widgetAction = new QWidgetAction(menu);
    widgetAction->setDefaultWidget(pluginCustomWidget);

    menu->addAction(widgetAction);
    setMenu(menu);
}

#include "moc_toolbuttonselectplugin.cpp"
