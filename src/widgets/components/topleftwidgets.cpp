// SPDX-FileCopyrightText: 2026 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "topleftwidgets.hpp"
#include "config-drawy.hpp"
#include "context/helpmenu.hpp"
#include "context/uicontext.hpp"
#include "frame.hpp"
#include "keybindings/actionmanager.hpp"
#include <KActionMenu>
#include <KColorSchemeManager>
#include <KColorSchemeMenu>
#include <KLocalizedString>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QActionGroup>
#include <QMenu>
#include <QFileDialog>
#include <QPainter>
#include <QStyle>
#include <QToolButton>

using namespace Qt::StringLiterals;
TopLeftWidgets::TopLeftWidgets(ActionManager *actionManager, QWidget *parent)
    : QWidget{parent}
    , m_layout{new QHBoxLayout{this}}
    , mHelpMenu(new HelpMenu(this))
    , mColorSchemeMenu(KColorSchemeMenu::createMenu(KColorSchemeManager::instance(), this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);

    // menu button
    auto menuFrame{new Frame{this}};
    auto menuFrameLayout = new QHBoxLayout{menuFrame};

    const int iconWidth{style()->pixelMetric(QStyle::PM_ToolBarIconSize)};
    const QSize iconSize{iconWidth, iconWidth};

    auto menuButton{new QToolButton{menuFrame}};
    menuButton->setIcon(QIcon::fromTheme(u"application-menu"_s));
    menuButton->setAutoRaise(true);
    menuButton->setIconSize(iconSize);
    menuButton->setToolTip(i18nc("@info:tooltip", "Open Menu"));
    menuButton->setPopupMode(QToolButton::InstantPopup);

    auto menu{new QMenu{this}};
    menuButton->setMenu(menu);

    auto boardButton = new QToolButton{menuFrame};
    boardButton->setText(i18n("Board"));
    boardButton->setIcon(QIcon::fromTheme(u"view-grid"_s));
    boardButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    boardButton->setAutoRaise(true);
    boardButton->setIconSize(iconSize);
    boardButton->setToolTip(i18n("Board color and grid"));
    boardButton->setPopupMode(QToolButton::InstantPopup);
    auto boardMenu = new QMenu(i18n("Board"), boardButton);
    boardButton->setMenu(boardMenu);
    KConfigGroup boardConfig(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
    auto gridAction = boardMenu->addAction(i18n("Show grid"));
    gridAction->setCheckable(true);
    gridAction->setChecked(boardConfig.readEntry("GridEnabled", true));
    connect(gridAction, &QAction::toggled, this, [this](bool enabled) {
        KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
        config.writeEntry("GridEnabled", enabled);
        config.sync();
        Q_EMIT boardAppearanceChanged();
    });
    boardMenu->addSeparator();
    auto palette = new QActionGroup(boardMenu);
    const QString selectedPreset = boardConfig.readEntry("Preset", QStringLiteral("system"));
    const auto addPreset = [this, boardMenu, palette, &selectedPreset](const QString &key, const QString &name, const QColor &color) {
        QPixmap swatch(18, 18);
        swatch.fill(Qt::transparent);
        QPainter p(&swatch);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(160, 170, 185), 1));
        p.setBrush(color);
        p.drawRoundedRect(QRectF(1, 1, 16, 16), 5, 5);
        p.end();
        auto action = boardMenu->addAction(QIcon(swatch), name);
        action->setCheckable(true);
        action->setChecked(key == selectedPreset);
        palette->addAction(action);
        connect(action, &QAction::triggered, this, [this, key] {
            KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
            config.writeEntry("Preset", key);
            config.sync();
            Q_EMIT boardAppearanceChanged();
        });
    };
    addPreset(QStringLiteral("system"), i18n("System color"), QColor(90, 100, 115));
    addPreset(QStringLiteral("midnight"), i18n("Midnight blue"), QColor("#111b2b"));
    addPreset(QStringLiteral("ocean"), i18n("Deep ocean"), QColor("#12313a"));
    addPreset(QStringLiteral("plum"), i18n("Velvet plum"), QColor("#302439"));
    addPreset(QStringLiteral("graphite"), i18n("Graphite"), QColor("#252a31"));
    addPreset(QStringLiteral("paper"), i18n("Warm paper"), QColor("#f5f0e5"));

    boardMenu->addSeparator();
    auto backgroundGroup = new QActionGroup(boardMenu);
    auto solidBackground = boardMenu->addAction(i18n("Solid background"));
    auto gradientBackground = boardMenu->addAction(i18n("Soft gradient"));
    auto wallpaperBackground = boardMenu->addAction(i18n("Wallpaper"));
    const QString backgroundMode = boardConfig.readEntry("BackgroundMode", QStringLiteral("gradient"));
    const QString wallpaperPath = boardConfig.readEntry("WallpaperPath", QString{});
    for (auto action : {solidBackground, gradientBackground, wallpaperBackground}) {
        action->setCheckable(true);
        backgroundGroup->addAction(action);
    }
    solidBackground->setChecked(backgroundMode == QLatin1String("solid"));
    gradientBackground->setChecked(backgroundMode == QLatin1String("gradient"));
    wallpaperBackground->setChecked(backgroundMode == QLatin1String("wallpaper"));
    wallpaperBackground->setEnabled(!wallpaperPath.isEmpty());
    const auto selectBackgroundMode = [this](const QString &mode) {
        KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
        config.writeEntry("BackgroundMode", mode);
        config.sync();
        Q_EMIT boardAppearanceChanged();
    };
    connect(solidBackground, &QAction::triggered, this, [selectBackgroundMode] { selectBackgroundMode(QStringLiteral("solid")); });
    connect(gradientBackground, &QAction::triggered, this, [selectBackgroundMode] { selectBackgroundMode(QStringLiteral("gradient")); });
    connect(wallpaperBackground, &QAction::triggered, this, [selectBackgroundMode] { selectBackgroundMode(QStringLiteral("wallpaper")); });

    auto chooseWallpaper = boardMenu->addAction(i18n("Choose wallpaper image…"));
    connect(chooseWallpaper, &QAction::triggered, this, [this, wallpaperBackground] {
        KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
        const QString path = QFileDialog::getOpenFileName(this, i18n("Choose wallpaper image"), config.readEntry("WallpaperPath", QString{}),
                                                          i18n("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif);;All files (*)"));
        if (path.isEmpty()) return;
        config.writeEntry("WallpaperPath", path);
        config.writeEntry("BackgroundMode", QStringLiteral("wallpaper"));
        config.sync();
        wallpaperBackground->setEnabled(true);
        wallpaperBackground->setChecked(true);
        Q_EMIT boardAppearanceChanged();
    });

    // Add more actions as required
    connect(menu, &QMenu::aboutToShow, this, [menu, boardMenu, actionManager, this]() -> void {
        menu->clear();
        menu->addAction(actionManager->action(KStandardActions::New));
        menu->addAction(actionManager->action(KStandardAction::OpenRecent));
        menu->addAction(actionManager->action(KStandardActions::Open));
        menu->addAction(actionManager->action(KStandardActions::Save));
        menu->addAction(actionManager->action(KStandardActions::SaveAs));
        menu->addAction(actionManager->action(ActionManager::Action::ExportAsImage));
        menu->addSeparator();
        menu->addAction(actionManager->action(ActionManager::Action::Clear));
        menu->addSeparator();
        menu->addMenu(boardMenu);
        menu->addAction(mColorSchemeMenu);
        menu->addAction(actionManager->action(KStandardActions::KeyBindings));
        menu->addAction(actionManager->action(KStandardActions::Preferences));
        menu->addSeparator();
        menu->addMenu(mHelpMenu->menu());
        menu->addSeparator();
#if HAVE_WHATSNEWSNGSUPPORT
        menu->addAction(actionManager->action(ActionManager::Action::WhatsNew));
        menu->addSeparator();
#endif
        menu->addAction(actionManager->action(KStandardActions::Quit));
    });

    // separator
    auto vLine{new QFrame{menuFrame}};
    vLine->setFrameShape(QFrame::VLine);
    vLine->setFixedHeight(menuButton->height());

    // save controls
    auto saveButton{new QToolButton{menuFrame}};
    saveButton->setAutoRaise(true);
    saveButton->setIconSize(iconSize);
    saveButton->setDefaultAction(actionManager->action(KStandardActions::Save));

    auto loadButton{new QToolButton{menuFrame}};
    loadButton->setAutoRaise(true);
    loadButton->setIconSize(iconSize);
    loadButton->setDefaultAction(actionManager->action(KStandardActions::Open));

    menuFrameLayout->addWidget(menuButton);
    menuFrameLayout->addWidget(boardButton);
    menuFrameLayout->addWidget(vLine);
    menuFrameLayout->addWidget(saveButton);
    menuFrameLayout->addWidget(loadButton);

    m_layout->addWidget(menuFrame);
}

#include "moc_topleftwidgets.cpp"
