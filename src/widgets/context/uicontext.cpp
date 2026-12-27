// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "uicontext.hpp"

#include "applicationcontext.hpp"
#include "canvas/canvas.hpp"
#include "common/constants.hpp"
#include "common/perftrace.hpp"
#include "common/utils/spellcheckhighlighter.hpp"
#include "components/bottomleftwidgets.hpp"
#include "components/frame.hpp"
#include "components/propertybar.hpp"
#include "components/toolbar.hpp"
#include "components/topleftwidgets.hpp"
#include "components/topwidgets.hpp"
#include "coordinatetransformer.hpp"
#include "data-structures/cachegrid.hpp"
#include "data-structures/quadtree.hpp"
#include "drawy_debug.h"
#include "drawy_perf_debug.h"
#include "drawyglobalconfig.h"
#include "event/event.hpp"
#include "iconmanager/iconmanager.hpp"
#include "keybindings/actionmanager.hpp"
#include "keybindings/keybindmanager.hpp"
#include "pluginform/pluginformmanager.hpp"
#include "properties/widgets/propertymanager.hpp"
#include "renderingcontext.hpp"
#include "selectioncontext.hpp"
#include "spatialcontext.hpp"
#include "tools/arrowtool.hpp"
#include "tools/customtool.hpp"
#include "tools/diamondtool.hpp"
#include "tools/ellipsetool.hpp"
#include "tools/erasertool.hpp"
#include "tools/freeformtool.hpp"
#include "tools/highlightertool.hpp"
#include "tools/lasertool.hpp"
#include "tools/imagetool.hpp"
#include "tools/linetool.hpp"
#include "tools/linedrawingtool.hpp"
#include "tools/movetool.hpp"
#include "tools/rectangletool.hpp"
#include "tools/selectiontool/selectiontool.hpp"
#include "tools/texttool.hpp"
#include <KLocalizedString>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QMenu>
#include <QToolButton>

UIContext::UIContext(ApplicationContext *context)
    : QObject{context}
    , m_keybindManager(new KeybindManager(this))
    , m_event(new Event())
    , mPluginFormManager(PluginFormManager::self())
    , m_applicationContext{context}
{
}

UIContext::~UIContext()
{
    delete m_event;
    qCDebug(DRAWY_LOG) << "Object deleted: UIContext";
}

void UIContext::initializeUIContext()
{
    m_actionManager = new ActionManager(m_keybindManager->actionCollection(), m_applicationContext);
    m_propertyBar = new PropertyBar(m_applicationContext, m_applicationContext->parentWidget());

    m_topWidgets = new TopWidgets(m_applicationContext, m_applicationContext->parentWidget());
    m_toolBar = new ToolBar(m_topWidgets);
    m_toolBar->addTool(std::make_shared<SelectionTool>(m_applicationContext), Tool::Type::Selection, i18nc("@action:button", "Selection"));
    m_toolBar->addTool(std::make_shared<FreeformTool>(m_applicationContext), Tool::Type::Freeform, i18nc("@action:button", "Free Form"));
    m_toolBar->addTool(std::make_shared<RectangleTool>(m_applicationContext), Tool::Type::Rectangle, i18nc("@action:button", "Rectangle"));
    m_toolBar->addTool(std::make_shared<DiamondTool>(m_applicationContext), Tool::Type::Diamond, i18nc("@action:button", "Diamond"));
    m_toolBar->addTool(std::make_shared<EllipseTool>(m_applicationContext), Tool::Type::Ellipse, i18nc("@action:button", "Ellipse"));
    m_toolBar->addTool(std::make_shared<ArrowTool>(m_applicationContext), Tool::Type::Arrow, i18nc("@action:button", "Arrow"));
    m_toolBar->addTool(std::make_shared<LineTool>(m_applicationContext), Tool::Type::Line, i18nc("@action:button", "Line"));
    m_toolBar->addTool(std::make_shared<EraserTool>(m_applicationContext), Tool::Type::Eraser, i18nc("@action:button", "Eraser"));
    m_toolBar->addTool(std::make_shared<TextTool>(m_applicationContext), Tool::Type::Text, i18nc("@action:button", "Text"));
    m_toolBar->addTool(std::make_shared<MoveTool>(m_applicationContext), Tool::Type::Move, i18nc("@action:button", "Move"));
    m_toolBar->addImageTool(std::make_shared<ImageTool>(m_applicationContext));
    m_toolBar->addCustomTool(std::make_shared<CustomTool>(m_applicationContext));
    m_toolBar->addTool(std::make_shared<HighlighterTool>(m_applicationContext), Tool::Type::Highlighter, i18nc("@action:button", "Highlighter"));
    m_toolBar->addTool(std::make_shared<LaserTool>(m_applicationContext), Tool::Type::Laser, i18nc("@action:button", "Laser pointer"));
    m_toolBar->addToolLockButton();

    connect(m_toolBar, &ToolBar::toolChanged, this, &UIContext::toolChanged);
    connect(m_toolBar, &ToolBar::toolbarShown, this, [this]() {
        if (!m_topWidgets->isInitialized()) {
            m_topWidgets->initialize();
        }
    });
    m_bottomLeftWidgets = new BottomLeftWidgets(m_actionManager, m_applicationContext->pageManager(), m_applicationContext->parentWidget());
    connect(m_bottomLeftWidgets, &BottomLeftWidgets::resetZoom, this, [this]() {
        m_applicationContext->renderingContext()->updateZoomFactor(1);
    });
    connect(m_applicationContext->renderingContext(), &RenderingContext::zoomFactorChanged, m_bottomLeftWidgets, &BottomLeftWidgets::zoomFactorChanged);
    m_topLeftWidgets = new TopLeftWidgets(m_actionManager, m_applicationContext->parentWidget());
    connect(m_topLeftWidgets, &TopLeftWidgets::boardAppearanceChanged, this, &UIContext::slotThemeChanged);

    m_propertyManager = new PropertyManager(m_actionManager, m_propertyBar);
    m_propertyBar->setPropertyManager(m_propertyManager);
    connect(m_toolBar, &ToolBar::toolChanged, m_propertyBar, &PropertyBar::updateProperties);
    connect(m_propertyManager, &PropertyManager::propertyUpdated, m_applicationContext->selectionContext(), &SelectionContext::updatePropertyOfSelectedItems);
    connect(m_propertyManager, &PropertyManager::propertyUpdated, m_propertyBar, &PropertyBar::updateToolProperties);
    connect(m_applicationContext->selectionContext(), &SelectionContext::selectionUpdated, m_propertyBar, &PropertyBar::updateToolProperties);
    connect(m_applicationContext->spatialContext(), &SpatialContext::undoRedoChanged, m_propertyBar, &PropertyBar::updateToolProperties);
    connect(m_applicationContext->renderingContext()->canvas(), &Canvas::customContextMenuRequested, this, &UIContext::showContextMenu);

    connect(this, &UIContext::themeChanged, &IconManager::instance(), &IconManager::slotUpdateIcons);
    connect(this, &UIContext::themeChanged, m_propertyManager, &PropertyManager::slotUpdateWidgets);

    connect(&IconManager::instance(), &IconManager::requestIconUpdate, this, []() -> void {
        IconManager::instance().slotUpdateIcons(isDarkTheme());
    });

    connect(DrawyGlobalConfig::self(), &DrawyGlobalConfig::configChanged, this, &UIContext::slotThemeChanged);
    slotThemeChanged();

    m_propertyBar->updateProperties(m_toolBar->curTool());
}

bool UIContext::isDarkTheme()
{
    const QColor bgColor = QGuiApplication::palette().color(QPalette::Window);
    return bgColor.lightnessF() < 0.5;
}

void UIContext::slotThemeChanged()
{
    const bool isDark = isDarkTheme();
    const KConfigGroup boardConfig(KSharedConfig::openConfig(), QStringLiteral("BoardAppearance"));
    const QString preset = boardConfig.readEntry("Preset", QStringLiteral("system"));
    QColor bgColor = isDark ? DrawyGlobalConfig::backgroundColorDark() : DrawyGlobalConfig::backgroundColorLight();
    if (preset == QLatin1String("midnight")) bgColor = QColor("#111b2b");
    else if (preset == QLatin1String("ocean")) bgColor = QColor("#12313a");
    else if (preset == QLatin1String("plum")) bgColor = QColor("#302439");
    else if (preset == QLatin1String("graphite")) bgColor = QColor("#252a31");
    else if (preset == QLatin1String("paper")) bgColor = QColor("#f5f0e5");
    QColor accent = isDark ? QColor("#c8b89d") : QColor("#77654f");
    if (preset == QLatin1String("midnight")) accent = QColor("#d2b37c");
    else if (preset == QLatin1String("ocean")) accent = QColor("#75c6af");
    else if (preset == QLatin1String("plum")) accent = QColor("#d3a4c4");
    else if (preset == QLatin1String("graphite")) accent = QColor("#c4b8a5");
    else if (preset == QLatin1String("paper")) accent = QColor("#986d4c");
    else if (preset == QLatin1String("system") && bgColor.hslSaturationF() > 0.12) {
        accent.setHslF(bgColor.hslHueF(), qMin(0.6, bgColor.hslSaturationF()), bgColor.lightnessF() < 0.5 ? 0.72 : 0.35);
    }
    QCoreApplication::instance()->setProperty("drawyBoardAccent", accent);
    auto rendering = m_applicationContext->renderingContext();
    rendering->canvas()->setBoardBackground(boardConfig.readEntry("BackgroundMode", QStringLiteral("gradient")),
                                            boardConfig.readEntry("WallpaperPath", QString{}));
    rendering->canvas()->setBoardGridEnabled(boardConfig.readEntry("GridEnabled", true));
    rendering->setCanvasBackground(bgColor);
    for (auto *frame : m_applicationContext->parentWidget()->findChildren<Frame *>()) frame->update();
    for (auto *button : m_applicationContext->parentWidget()->findChildren<QToolButton *>()) button->update();
    Q_EMIT themeChanged(isDark);
}

ToolBar *UIContext::toolBar() const
{
    return m_toolBar;
}

TopWidgets *UIContext::topWidgets() const
{
    return m_topWidgets;
}

PropertyBar *UIContext::propertyBar() const
{
    return m_propertyBar;
}

BottomLeftWidgets *UIContext::bottomLeftWidgets() const
{
    return m_bottomLeftWidgets;
}

TopLeftWidgets *UIContext::topLeftWidgets() const
{
    return m_topLeftWidgets;
}

KeybindManager *UIContext::keybindManager() const
{
    return m_keybindManager;
}

ActionManager *UIContext::actionManager() const
{
    return m_actionManager;
}

PropertyManager *UIContext::propertyManager() const
{
    return m_propertyManager;
}

Event *UIContext::appEvent() const
{
    return m_event;
}

void UIContext::toolChanged(Tool &tool)
{
    auto *renderingContext = m_applicationContext->renderingContext();
    const bool clearSelection = tool.type() != Tool::Type::Selection && !m_applicationContext->selectionContext()->selectedItems().empty();
    if (tool.type() != Tool::Type::Selection) {
        m_applicationContext->selectionContext()->reset();
    }
    if (clearSelection) {
        renderingContext->markForRender();
    }

    auto canvas{renderingContext->canvas()};

    if (m_lastTool != nullptr) {
        m_lastTool->cleanup();
    }

    m_lastTool = &tool;
    canvas->setDrawingCursorEnabled(tool.type() == Tool::Type::Freeform || tool.type() == Tool::Type::Highlighter
                                    || tool.type() == Tool::Type::Line || tool.type() == Tool::Type::Arrow);
    canvas->setCursor(tool.cursor());
    if (PerfTrace::enabled()) {
        qCWarning(DRAWY_PERF_LOG).nospace()
            << "stage=tool_change type=" << int(tool.type())
            << " cursor_shape=" << int(canvas->cursor().shape());
    }
    canvas->setFocus(Qt::OtherFocusReason);

    renderingContext->markForUpdate();
}

void UIContext::reset()
{
    m_lastTool = nullptr;
    toolBar()->changeTool(Tool::Type::Selection);
}

void UIContext::showContextMenu() const
{
    auto *lineTool = dynamic_cast<LineDrawingTool *>(&toolBar()->curTool());
    if (lineTool && lineTool->isDrawing()) return;
    const auto menu = new QMenu(m_applicationContext->parentWidget());
    if (toolBar()->curTool().type() == Tool::Type::Selection) {
        const QList<std::shared_ptr<Item>> items = dynamic_cast<SelectionTool &>(toolBar()->curTool()).getItemsUnderCursor(m_applicationContext);
        if (items.size() == 1 && items.at(0)->locked()) {
            menu->addAction(actionManager()->action(ActionManager::Action::UnLockItem));
            menu->exec(QCursor::pos());
            toolBar()->curTool().cleanup();
            delete menu;
            return;
        }
    }

    const auto &allItems{m_applicationContext->spatialContext()->quadtree().getAllItems()};
    const auto &selectedItems{m_applicationContext->selectionContext()->selectedItems()};

    const bool hasItems{!allItems.empty()};
    const bool hasSelection{!selectedItems.empty()};

    if (hasSelection && selectedItems.size() == 1 && (*selectedItems.begin())->formType() == Item::FormType::Text) {
        const auto textItem = std::dynamic_pointer_cast<TextItem>(*selectedItems.begin());
        if (textItem->mode() == TextItem::Mode::Edit) {
            if (showSpellCheckMenu(textItem, QCursor::pos())) {
                delete menu;
                return;
            }
        }
    }
    if (hasSelection) {
        menu->addAction(actionManager()->action(KStandardActions::Copy));
    }

    menu->addAction(actionManager()->action(KStandardActions::Paste));

    if (hasSelection) {
        menu->addAction(actionManager()->action(ActionManager::Action::DeleteSelection));
        menu->addAction(actionManager()->action(ActionManager::Action::DuplicateSelection));
    }

    // only show option to select all if everything is not selected
    if (hasItems && allItems.size() != static_cast<qsizetype>(selectedItems.size())) {
        menu->addAction(actionManager()->action(KStandardActions::SelectAll));
    }

    menu->addSeparator();

    const bool hasSelectedItems = selectedItems.size() > 1;

    if (hasSelectedItems) {
        menu->addAction(actionManager()->action(ActionManager::Action::GroupItems));
    }

    const bool hasGroups{std::ranges::any_of(selectedItems, [](const auto &item) -> bool {
        return item->formType() == Item::FormType::Group;
    })};

    if (hasGroups) {
        menu->addAction(actionManager()->action(ActionManager::Action::UngroupItems));
    }

    if (hasSelection) {
        auto reorderMenu = new QMenu(i18nc("Title of a submenu inside the context menu which "
                                           "allows users to reorder items",
                                           "Reorder"),
                                     menu);

        reorderMenu->addAction(actionManager()->action(ActionManager::Action::BringToFront));
        reorderMenu->addAction(actionManager()->action(ActionManager::Action::BringForward));
        reorderMenu->addAction(actionManager()->action(ActionManager::Action::SendBackward));
        reorderMenu->addAction(actionManager()->action(ActionManager::Action::SendToBack));

        menu->addMenu(reorderMenu);

        if (hasSelectedItems) {
            auto alignmentMenu = new QMenu(i18nc("Title of a submenu inside the context menu which allows users to align items", "Align"), menu);

            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignTop));
            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignVerticalCenter));
            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignBottom));
            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignLeft));
            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignHorizontalCenter));
            alignmentMenu->addAction(actionManager()->action(ActionManager::Action::AlignRight));

            menu->addMenu(alignmentMenu);
        }
        menu->addSeparator();
        menu->addAction(actionManager()->action(ActionManager::Action::ExportSelectedElementsAsImage));
    }

    if (selectedItems.size() == 1) {
        menu->addSeparator();
        if ((*selectedItems.begin())->locked()) {
            menu->addAction(actionManager()->action(ActionManager::Action::UnLockItem));
        } else {
            menu->addAction(actionManager()->action(ActionManager::Action::LockItems));
        }
    }

    menu->addSeparator();

    menu->addAction(actionManager()->action(KStandardActions::FullScreen));

    menu->addSeparator();

    menu->addAction(actionManager()->action(KStandardActions::Preferences));

    if (m_applicationContext->debug()) {
        menu->addAction(actionManager()->action(ActionManager::Action::Debug));
    }

    menu->addSeparator();

    menu->addAction(actionManager()->action(KStandardActions::Quit));

    menu->exec(QCursor::pos());

    toolBar()->curTool().cleanup();
    delete menu;
}

bool UIContext::showSpellCheckMenu(const std::shared_ptr<TextItem> &textItem, const QPoint &globalPos) const
{
    const auto viewPos = m_applicationContext->renderingContext()->canvas()->mapFromGlobal(globalPos);
    const auto worldPos = m_applicationContext->spatialContext()->coordinateTransformer().viewToWorld(viewPos);

    QTextCursor cursor = textItem->cursor();
    cursor.setPosition(textItem->getIndexFromCursor(worldPos));
    cursor.select(QTextCursor::WordUnderCursor);
    const QString word = cursor.selectedText();

    if (!textItem->highlighter()->isMisspelled(word, cursor.block().text())) {
        return false;
    }

    const auto suggestions = textItem->highlighter()->getSuggestions(word);

    auto updateUI = [this] {
        m_applicationContext->renderingContext()->cacheGrid().markAllDirty();
        m_applicationContext->renderingContext()->markForRender();
        m_applicationContext->renderingContext()->markForUpdate();
    };

    // apply selection
    textItem->cursor() = cursor;
    textItem->setDirty(true);
    updateUI();

    const auto spellMenu = new QMenu(m_applicationContext->parentWidget());

    if (!suggestions.isEmpty()) {
        for (const QString &suggestion : suggestions) {
            const QAction *action = spellMenu->addAction(suggestion);

            connect(action, &QAction::triggered, action, [this, textItem, cursor, suggestion, updateUI]() mutable {
                cursor.insertText(suggestion);
                textItem->setDirty(true);
                m_applicationContext->spatialContext()->quadtree().deleteItem(textItem);
                m_applicationContext->spatialContext()->quadtree().insertItem(textItem);
                updateUI();
            });
        }
    } else {
        spellMenu->addAction(i18n("No Suggestions"))->setEnabled(false);
    }

    spellMenu->addSeparator();

    connect(spellMenu->addAction(i18n("Add to Dictionary")), &QAction::triggered, spellMenu, [textItem, word, updateUI] {
        textItem->highlighter()->addWordToDictionary(word);
        updateUI();
    });

    connect(spellMenu->addAction(i18n("Ignore")), &QAction::triggered, spellMenu, [textItem, word, updateUI] {
        textItem->highlighter()->ignoreWord(word);
        updateUI();
    });

    spellMenu->exec(globalPos);
    delete spellMenu;
    return true;
}

#include "moc_uicontext.cpp"
