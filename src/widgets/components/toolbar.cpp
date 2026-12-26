// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "toolbar.hpp"
#include "components/toolbuttonplugin.hpp"
#include "components/toolbuttonselectplugin.hpp"
#include "components/toolbuttonspluginwidget.hpp"
#include "iconmanager/iconmanager.hpp"
#include <KLocalizedString>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QActionGroup>
#include <QAbstractButton>
#include <QMenu>
#include "tools/linedrawingtool.hpp"
#include "common/boardappearance.hpp"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QStyle>
#include <QToolButton>
#include <QPainter>
#include <QStylePainter>
#include <QStyleOptionToolButton>
#include <QVariantAnimation>

namespace {
class AnimatedToolButton final : public QToolButton
{
public:
    explicit AnimatedToolButton(QWidget *parent) : QToolButton(parent)
    {
        m_animation.setDuration(190);
        m_animation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_glow = value.toReal();
            update();
        });
        connect(this, &QToolButton::toggled, this, [this](bool selected) {
            m_animation.stop();
            m_animation.setStartValue(m_glow);
            m_animation.setEndValue(selected ? 1.0 : 0.0);
            m_animation.start();
        });
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QStyleOptionToolButton option;
        initStyleOption(&option);
        option.state &= ~(QStyle::State_On | QStyle::State_Sunken | QStyle::State_MouseOver);
        QStylePainter painter(this);
        painter.drawComplexControl(QStyle::CC_ToolButton, option);
        if (m_glow <= 0) return;
        painter.setRenderHint(QPainter::Antialiasing);
        QColor color = BoardAppearance::accent();
        color.setAlphaF(0.95 * m_glow);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(width() / 2.0, height() - 3.5), 2.8 * m_glow, 2.8 * m_glow);
    }

private:
    QVariantAnimation m_animation;
    qreal m_glow{0};
};
}

using namespace Qt::Literals::StringLiterals;
ToolBar::ToolBar(QWidget *parent)
    : Frame{parent}
    , m_group(new QButtonGroup(this))
    , m_layout(new QHBoxLayout(this))
{
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);
    m_layout->setSpacing(style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing));
    connect(m_group, &QButtonGroup::idClicked, this, &ToolBar::onToolChanged);
    m_toolLocked = KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("DrawingModes")).readEntry("ToolLocked", false);
}

ToolBar::~ToolBar() = default;

void ToolBar::addToolLockButton()
{
    if (m_lockButton) {
        return;
    }
    m_lockButton = new AnimatedToolButton(this);
    m_lockButton->setFocusPolicy(Qt::NoFocus);
    m_lockButton->setAutoRaise(true);
    m_lockButton->setCheckable(true);
    m_lockButton->setIconSize(QSize{style()->pixelMetric(QStyle::PM_ToolBarIconSize), style()->pixelMetric(QStyle::PM_ToolBarIconSize)});
    m_lockButton->setChecked(m_toolLocked);
    m_lockButton->setIcon(QIcon::fromTheme(m_toolLocked ? u"lock"_s : u"unlock"_s));
    m_lockButton->setToolTip(i18n("Keep drawing tool active (Q)"));
    connect(m_lockButton, &QToolButton::toggled, this, &ToolBar::setToolLocked);
    m_layout->addWidget(m_lockButton);
}

bool ToolBar::isToolLocked() const
{
    return m_toolLocked;
}

void ToolBar::setToolLocked(bool locked)
{
    m_toolLocked = locked;
    if (m_lockButton) {
        m_lockButton->setChecked(locked);
        m_lockButton->setIcon(QIcon::fromTheme(locked ? u"lock"_s : u"unlock"_s));
    }
    KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("DrawingModes")).writeEntry("ToolLocked", locked);
}

Tool &ToolBar::curTool() const
{
    const Tool::Type curID{static_cast<Tool::Type>(m_group->checkedId())};

    if (!m_tools.contains(curID)) {
        throw std::logic_error("Trying to access a non existent tool");
    }

    return *m_tools.at(curID);
}

void ToolBar::addCustomTool(const std::shared_ptr<CustomTool> &tool)
{
    if (!tool) {
        return;
    }

    auto buttonsPluginWidget = new ToolButtonsPluginWidget(this, this);
    m_tools[Tool::Type::Custom] = tool;
    buttonsPluginWidget->setTool(tool);
    m_group->addButton(buttonsPluginWidget->toolButtonPlugin(), static_cast<int>(Tool::Type::Custom));
    m_layout->addWidget(buttonsPluginWidget->toolButtonPlugin());
    m_layout->addWidget(buttonsPluginWidget->toolButtonSelectPlugin());
    m_layout->addWidget(buttonsPluginWidget->physicsButton());
    connect(buttonsPluginWidget, &ToolButtonsPluginWidget::toolChanged, this, &ToolBar::toolChanged);
}

void ToolBar::addImageTool(const std::shared_ptr<Tool> &tool)
{
    if (!tool) {
        return;
    }

    auto btn = new AnimatedToolButton(this);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setToolTip(i18nc("@action:button", "Image"));
    btn->setIcon(QIcon::fromTheme(tool->icon()));
    btn->setAutoRaise(true);
    btn->setCheckable(true);

    const int iconSize{style()->pixelMetric(QStyle::PM_ToolBarIconSize)};
    btn->setIconSize(QSize{iconSize, iconSize});

    m_tools[Tool::Type::Image] = tool;
    m_group->addButton(btn, static_cast<int>(Tool::Type::Image));
    m_layout->addWidget(btn);
}

void ToolBar::addTool(const std::shared_ptr<Tool> &tool, Tool::Type type, const QString &name)
{
    if (!tool) {
        return;
    }

    if (type == Tool::Type::Custom || type == Tool::Type::Image) {
        return;
    }

    auto btn = new AnimatedToolButton(this);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setToolTip(name);
    btn->setAutoRaise(true);

    if (tool->useCustomIcon()) {
        IconManager::instance().setIcon(btn, tool->icon());
    } else {
        btn->setIcon(QIcon::fromTheme(tool->icon()));
    }

    const int iconSize{style()->pixelMetric(QStyle::PM_ToolBarIconSize)};
    btn->setIconSize(QSize{iconSize, iconSize});

    btn->setCheckable(true);

    if (type == Tool::Type::Line) {
        auto *lineTool = dynamic_cast<LineDrawingTool *>(tool.get());
        KConfigGroup group(KSharedConfig::openConfig(), QStringLiteral("DrawingModes"));
        lineTool->setSmooth(group.readEntry("SmoothLine", true));
        auto *menu = new QMenu(btn);
        auto *modes = new QActionGroup(menu);
        auto *smooth = menu->addAction(i18n("Smooth curve"));
        auto *sharp = menu->addAction(i18n("Straight segments"));
        for (auto *action : {smooth, sharp}) { action->setCheckable(true); modes->addAction(action); }
        smooth->setChecked(lineTool->isSmooth());
        sharp->setChecked(!lineTool->isSmooth());
        connect(smooth, &QAction::triggered, this, [this, lineTool]() {
            lineTool->setSmooth(true);
            KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("DrawingModes")).writeEntry("SmoothLine", true);
            changeTool(Tool::Type::Line);
        });
        connect(sharp, &QAction::triggered, this, [this, lineTool]() {
            lineTool->setSmooth(false);
            KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("DrawingModes")).writeEntry("SmoothLine", false);
            changeTool(Tool::Type::Line);
        });
        btn->setMenu(menu);
        btn->setPopupMode(QToolButton::MenuButtonPopup);
    }

    m_tools[type] = tool;
    m_group->addButton(btn, static_cast<int>(type));
    m_layout->addWidget(btn);
    if (m_tools.size() == 1) {
        btn->setChecked(true);
        Q_EMIT toolChanged(*tool);
    }
}

void ToolBar::changeTool(Tool::Type type)
{
    const int id{static_cast<int>(type)};

    m_group->button(id)->setChecked(true);
    Q_EMIT toolChanged(curTool());
}

void ToolBar::selectPreviousTool()
{
    selectAdjacentTool(-1);
}

void ToolBar::selectNextTool()
{
    selectAdjacentTool(1);
}

void ToolBar::selectAdjacentTool(int direction)
{
    const int currentIndex = m_layout->indexOf(m_group->checkedButton());
    if (currentIndex < 0) {
        return;
    }

    for (int index = currentIndex + direction; index >= 0 && index < m_layout->count(); index += direction) {
        auto *button = qobject_cast<QAbstractButton *>(m_layout->itemAt(index)->widget());
        if (!button || !button->isVisible() || !button->isEnabled()) {
            continue;
        }
        const int id = m_group->id(button);
        if (id >= 0) {
            changeTool(static_cast<Tool::Type>(id));
            return;
        }
    }
}

Tool &ToolBar::tool(Tool::Type type) const
{
    return *m_tools.at(type);
}

void ToolBar::onToolChanged([[maybe_unused]] int id)
{
    Q_EMIT toolChanged(curTool());
}

void ToolBar::showEvent([[maybe_unused]] QShowEvent *event)
{
    Q_EMIT toolbarShown();
}

#include "moc_toolbar.cpp"
