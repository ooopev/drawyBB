// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "window.hpp"

#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QWindow>
#include <QMenu>

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KStandardAction>
#include <KStandardActions>
#include <KWindowConfig>

#include "boardlayout.hpp"
#include "canvas/canvas.hpp"
#include "common/constants.hpp"
#include "common/utils/spellcheckhighlighter.hpp"
#include "components/bottomleftwidgets.hpp"
#include "components/propertybar.hpp"
#include "components/topleftwidgets.hpp"
#include "components/topwidgets.hpp"
#include "context/applicationcontext.hpp"
#include "context/renderingcontext.hpp"
#include "context/selectioncontext.hpp"
#include "context/spatialcontext.hpp"
#include "context/uicontext.hpp"
#include "controller/controller.hpp"
#include "drawy_debug.h"
#include "drawyglobalconfig.h"
#include "jobs/autosavejob.hpp"
#include "jobs/autosavejobutil.hpp"
#include "jobs/restoreautosavejob.hpp"
#include "keybindings/actionmanager.hpp"
#include "keybindings/keybindmanager.hpp"

#if WITH_DBUS
#include "dbus/managepowermanagement.hpp"
#endif
#if HAVE_KUSERFEEDBACK
#include "userfeedback/userfeedbackmanager.hpp"
#include <KUserFeedback/NotificationPopup>
#include <KUserFeedback/Provider>
#endif
using namespace Qt::Literals::StringLiterals;

namespace
{
const char myConfigGroupName[] = "MainWindow";
}

MainWindow::MainWindow(
#if HAVE_WHATSNEWSNGSUPPORT
    const QList<KAboutRelease> &releases,
#endif
    QWidget *parent)
    : QWidget(parent)
    , mApplicationContext(new ApplicationContext(this))
#if WITH_DBUS
    , mManagePowerManagement(new ManagePowerManagement(this))
#endif
{
    SpellCheckHighlighter::init();
    loadCustomFonts();
    m_autoSaveJob = new AutoSaveJob{mApplicationContext, this};
    auto layout{new BoardLayout(this)};
    auto controller{new Controller(mApplicationContext, this)};

    auto renderingContext{mApplicationContext->renderingContext()};
    auto uiContext{mApplicationContext->uiContext()};
#if HAVE_WHATSNEWSNGSUPPORT
    uiContext->actionManager()->setReleasesInfo(releases);
#endif
    connect(this, &MainWindow::paletteChanged, uiContext, &UIContext::slotThemeChanged);
    renderingContext->canvas()->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    layout->setMargins(10);
    layout->setLeftWidget(uiContext->propertyBar());
    layout->setTopWidget(uiContext->topWidgets());
    layout->setTopLeftWidget(uiContext->topLeftWidgets());
    layout->setBottomLeftWidget(uiContext->bottomLeftWidgets());
    layout->setCentralWidget(renderingContext->canvas());

    for (QWidget *panel : {static_cast<QWidget *>(uiContext->topWidgets()), static_cast<QWidget *>(uiContext->propertyBar())}) {
        panel->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(panel, &QWidget::customContextMenuRequested, this, [this, panel](const QPoint &pos) {
            showPanelMenu(panel->mapToGlobal(pos));
        });
    }

    connect(renderingContext->canvas(), &Canvas::mousePressed, controller, &Controller::mousePressed);
    connect(renderingContext->canvas(), &Canvas::mouseMoved, controller, &Controller::mouseMoved);
    connect(renderingContext->canvas(), &Canvas::mouseReleased, controller, &Controller::mouseReleased);
    connect(renderingContext->canvas(), &Canvas::keyPressed, controller, &Controller::keyPressed);
    connect(renderingContext->canvas(), &Canvas::keyReleased, controller, &Controller::keyReleased);
    connect(renderingContext->canvas(), &Canvas::inputMethodInvoked, controller, &Controller::inputMethodInvoked);
    connect(renderingContext->canvas(), &Canvas::inputMethodQueryInvoked, controller, &Controller::inputMethodQueryInvoked);
    connect(renderingContext->canvas(), &Canvas::tablet, controller, &Controller::tablet);
    connect(renderingContext->canvas(), &Canvas::wheel, controller, &Controller::wheel);
    connect(renderingContext->canvas(), &Canvas::nativeGesture, controller, &Controller::nativeGesture);
    connect(renderingContext->canvas(), &Canvas::leave, controller, &Controller::leave);
    connect(renderingContext->canvas(), &Canvas::dragEnter, controller, &Controller::dragEnter);
    connect(renderingContext->canvas(), &Canvas::dragMove, controller, &Controller::dragMove);
    connect(renderingContext->canvas(), &Canvas::dragLeave, controller, &Controller::dragLeave);
    connect(renderingContext->canvas(), &Canvas::drop, controller, &Controller::drop);

    auto restoreAutoSaveJob = new RestoreAutoSaveJob(mApplicationContext, this);
    restoreAutoSaveJob->setParentWidget(this);
    restoreAutoSaveJob->start();

    AutoSaveJobUtil::createAutoSaveStandardPath();
    m_autoSaveJob->start();

    auto actionCollection{mApplicationContext->uiContext()->keybindManager()->actionCollection()};
    QAction *fullScreenAction = KStandardAction::fullScreen(nullptr, nullptr, this, actionCollection);
    fullScreenAction->setChecked(isFullScreen());
    connect(fullScreenAction, &QAction::toggled, this, &MainWindow::viewFullScreen);

    KStandardActions::quit(this, &MainWindow::close, actionCollection);

    updateWindowTitle();
    connect(mApplicationContext, &ApplicationContext::currentFileStateChanged, this, &MainWindow::updateWindowTitle);
    actionCollection->associateWidget(this);

    readConfig();
#if HAVE_KUSERFEEDBACK
    auto userFeedBackNotificationPopup = new KUserFeedback::NotificationPopup(this);
    userFeedBackNotificationPopup->setFeedbackProvider(UserFeedBackManager::self()->userFeedbackProvider());
#endif
}

MainWindow::~MainWindow() = default;

void MainWindow::loadCustomFonts()
{
    int fontID = QFontDatabase::addApplicationFont(u":/fonts/FuzzyBubbles.ttf"_s);
    if (fontID == -1) {
        qCWarning(DRAWY_LOG) << "Failed to load font: FuzzyBubbles";
    }

    fontID = QFontDatabase::addApplicationFont(u":/fonts/FuzzyBubbles-Bold.ttf"_s);
    if (fontID == -1) {
        qCWarning(DRAWY_LOG) << "Failed to load font: FuzzyBubbles-Bold";
    }

    fontID = QFontDatabase::addApplicationFont(u":/fonts/Inter.ttf"_s);
    if (fontID == -1) {
        qCWarning(DRAWY_LOG) << "Failed to load font: Inter";
    }
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (DrawyGlobalConfig::self()->autoSaveEnabled()) {
        m_autoSaveJob->saveFile();
        writeConfig();
        e->accept();
        return;
    }

    if (mApplicationContext->currentFileModified()) {
        if (mApplicationContext->uiContext()->actionManager()->confirmSaveAfterModification()) {
            writeConfig();
            e->accept();
        } else {
            e->ignore();
        }
        return;
    }

    writeConfig();
    e->accept();
}

void MainWindow::activeDebug()
{
    mApplicationContext->setDebug(true);
}

void MainWindow::viewFullScreen(bool fullScreen)
{
#if WITH_DBUS
    if (DrawyGlobalConfig::self()->enabledInFullScreen()) {
        if (fullScreen) {
            mManagePowerManagement->inhibitPowerManagement();
        } else {
            mManagePowerManagement->allowPowerManagement();
        }
    }
#endif
    KToggleFullScreenAction::setFullScreen(this, fullScreen);
}

void MainWindow::loadFile(const QString &fileName)
{
    auto actionManager{mApplicationContext->uiContext()->actionManager()};
    actionManager->loadFile(fileName);
}

void MainWindow::updateWindowTitle()
{
    const QFileInfo currentFileInfo(mApplicationContext->currentFileName());
    QString fileName{currentFileInfo.fileName()};

    if (mApplicationContext->currentFileModified()) {
        fileName.append(u" *"_s);
    }

    setWindowTitle(i18nc("@title:window %1 is a filename", "%1 — Drawy", fileName));
}

void MainWindow::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        Q_EMIT paletteChanged();
    }
}

void MainWindow::applyPanelPositions()
{
    auto *board = static_cast<BoardLayout *>(layout());
    auto *ui = mApplicationContext->uiContext();
    board->setTopWidget(nullptr);
    board->setBottomWidget(nullptr);
    board->setLeftWidget(nullptr);
    board->setRightWidget(nullptr);
    if (m_toolbarAtBottom) {
        board->setBottomWidget(ui->topWidgets());
    } else {
        board->setTopWidget(ui->topWidgets());
    }
    if (m_propertiesAtRight) {
        board->setRightWidget(ui->propertyBar());
    } else {
        board->setLeftWidget(ui->propertyBar());
    }
    board->invalidate();
    updateGeometry();
}

void MainWindow::showPanelMenu(const QPoint &pos)
{
    QMenu menu(this);
    auto *toolbar = menu.addMenu(i18n("Tools panel"));
    auto *top = toolbar->addAction(i18n("Top"));
    auto *bottom = toolbar->addAction(i18n("Bottom"));
    auto *properties = menu.addMenu(i18n("Properties panel"));
    auto *left = properties->addAction(i18n("Left"));
    auto *right = properties->addAction(i18n("Right"));
    top->setCheckable(true);
    bottom->setCheckable(true);
    left->setCheckable(true);
    right->setCheckable(true);
    top->setChecked(!m_toolbarAtBottom);
    bottom->setChecked(m_toolbarAtBottom);
    left->setChecked(!m_propertiesAtRight);
    right->setChecked(m_propertiesAtRight);
    QAction *chosen = menu.exec(pos);
    if (!chosen) {
        return;
    }
    if (chosen == top || chosen == bottom) {
        m_toolbarAtBottom = chosen == bottom;
    } else {
        m_propertiesAtRight = chosen == right;
    }
    applyPanelPositions();
    writeConfig();
}

void MainWindow::readConfig()
{
    create(); // ensure a window is created
    if (!windowHandle()) {
        return;
    }

    const KConfigGroup group(KSharedConfig::openStateConfig(), QLatin1StringView(myConfigGroupName));
    KWindowConfig::restoreWindowSize(windowHandle(), group);
    resize(windowHandle()->size()); // workaround for QTBUG-40584

    m_toolbarAtBottom = group.readEntry("ToolbarAtBottom", false);
    m_propertiesAtRight = group.readEntry("PropertiesAtRight", false);
    applyPanelPositions();

    if (group.readEntry("FullScreen", false)) {
        viewFullScreen(true);
    }
}

void MainWindow::writeConfig() const
{
    if (!windowHandle()) {
        return;
    }

    KConfigGroup group(KSharedConfig::openStateConfig(), QLatin1StringView(myConfigGroupName));
    group.writeEntry("FullScreen", isFullScreen());
    group.writeEntry("ToolbarAtBottom", m_toolbarAtBottom);
    group.writeEntry("PropertiesAtRight", m_propertiesAtRight);
    KWindowConfig::saveWindowSize(windowHandle(), group);
}

#include "moc_window.cpp"
