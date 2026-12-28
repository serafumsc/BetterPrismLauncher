// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://gnu.org>.
 */
#include "MainWindow.h"
#include "ui_MainWindow.h"
#include "Application.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPolygonF>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVariant>
#include <QXmlStreamReader>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressDialog>
#include <QShortcut>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QWidget>
#include <QWidgetAction>
#include <memory>

#include <BaseInstance.h>
#include <BuildConfig.h>
#include <DesktopServices.h>
#include <InstanceList.h>
#include <MMCZip.h>
#include <icons/IconList.h>
#include <java/JavaInstallList.h>
#include <java/JavaUtils.h>
#include <launch/LaunchTask.h>
#include <minecraft/MinecraftInstance.h>
#include <minecraft/auth/AccountList.h>
#include <net/ApiDownload.h>
#include <net/NetJob.h>
#include <news/NewsChecker.h>
#include <tools/BaseProfiler.h>
#include <updater/ExternalUpdater.h>
#include "InstanceWindow.h"

#include "ui/GuiUtil.h"
#include "ui/ViewLogWindow.h"
#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/CopyInstanceDialog.h"
#include "ui/dialogs/CreateShortcutDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/ExportPackDialog.h"
#include "ui/dialogs/IconPickerDialog.h"
#include "ui/dialogs/ImportResourceDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "ui/dialogs/NewsDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/instanceview/InstanceDelegate.h"
#include "ui/instanceview/InstanceProxyModel.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/themes/ITheme.h"
#include "ui/themes/ThemeManager.h"
#include "ui/widgets/LabeledToolButton.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFile.h"
#include "minecraft/WorldList.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "minecraft/mod/TexturePackFolderModel.h"
#include "minecraft/mod/tasks/LocalResourceParse.h"

#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/flame/FlameModIndex.h"

#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"
#include "Json.h"
#include "KonamiCode.h"
#include "MMCTime.h"

namespace {
QString profileInUseFilter(const QString& profile, bool used)
{
    if (used) {
        return QObject::tr("%1 (in use)").arg(profile);
    }
    return profile;
}

QIcon makeOfflineLauncherIcon(int tabIdx)
{
    if (tabIdx == 0)
        return APPLICATION->logo();
    QPixmap pix(32, 32);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(35, 39, 46));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(2, 2, 28, 28, 6, 6);

    if (tabIdx == 1) {
        QPolygonF tri;
        tri << QPointF(16, 5) << QPointF(27, 25) << QPointF(5, 25);
        QLinearGradient grad(5, 5, 27, 25);
        grad.setColorAt(0.0, QColor(90, 200, 250));
        grad.setColorAt(0.5, QColor(120, 220, 110));
        grad.setColorAt(1.0, QColor(255, 190, 70));
        p.setBrush(grad);
        p.drawPolygon(tri);
    } else {
        p.setBrush(QColor(168, 108, 56));
        p.drawEllipse(9, 6, 14, 20);
        p.setPen(QPen(QColor(110, 65, 30), 1.5));
        p.drawLine(10, 12, 22, 16);
        p.drawLine(22, 12, 10, 16);
        p.drawLine(10, 18, 22, 22);
        p.drawLine(22, 18, 10, 22);
    }
    return QIcon(pix);
}

struct BranchSpec {
    QString title;
    int tabIndex;
    QString ghUrl;
    QString apiUrl;
    QString discordUrl;
    QString wikiUrl;
    QString feedUrl;
};

QList<BranchSpec> getBranches()
{
    const QString gh = QStringLiteral("https://github.com");
    const QString api = QStringLiteral("https://") + QStringLiteral("api.") + QStringLiteral("github.com") + QStringLiteral("/repos");
    const QString prism = QStringLiteral("https://prismlauncher.org");
    const QString pinecone = QStringLiteral("https://pineconemc.ru");
    const QString discord = QStringLiteral("https://") + QStringLiteral("discord.gg/5kcBCvnbTp");

    return {
        { QStringLiteral("BetterPrismLauncher"), 0,
          gh + QStringLiteral("/serafumsc/BetterPrismLauncher"),
          api + QStringLiteral("/serafumsc/BetterPrismLauncher/releases/latest"),
          discord,
          QStringLiteral("https://minecraft.wiki"),
          gh + QStringLiteral("/serafumsc/BetterPrismLauncher/releases.atom") },
        { QStringLiteral("PrismLauncher"), 1,
          gh + QStringLiteral("/PrismLauncher/PrismLauncher"),
          api + QStringLiteral("/PrismLauncher/PrismLauncher/releases/latest"),
          prism + QStringLiteral("/discord"),
          prism + QStringLiteral("/wiki/"),
          prism + QStringLiteral("/feed/feed.xml") },
        { QStringLiteral("PineconeMC"), 2,
        gh + QStringLiteral("/ElyPrismLauncher/Launcher"),
          api + QStringLiteral("/ElyPrismLauncher/Launcher/releases/latest"),
          discord,
          prism + QStringLiteral("/wiki/"),
        gh + QStringLiteral("/ElyPrismLauncher/Launcher/releases.atom") }
    };
}

void triggerBranchReleaseCheck(QWidget* parent, const BranchSpec& b)
{
    auto* nam = new QNetworkAccessManager(parent);
    QNetworkRequest req{ QUrl(b.apiUrl) };
    req.setHeader(QNetworkRequest::UserAgentHeader, BuildConfig.USER_AGENT);
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto* reply = nam->get(req);
    QObject::connect(reply, &QNetworkReply::finished, parent, [parent, reply, nam, b]() {
        reply->deleteLater();
        nam->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            DesktopServices::openUrl(QUrl(b.ghUrl + QStringLiteral("/releases")));
            return;
        }
        const auto obj = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = obj.value(QStringLiteral("tag_name")).toString();
        const QString htmlUrl = obj.value(QStringLiteral("html_url")).toString();
        if (tag.isEmpty()) {
            DesktopServices::openUrl(QUrl(b.ghUrl + QStringLiteral("/releases")));
            return;
        }
        const auto ans = QMessageBox::question(
            parent, QObject::tr("Обновление %1").arg(b.title),
            QObject::tr("Последний доступный релиз %1: <b>%2</b>\n\nОткрыть страницу скачивания?").arg(b.title, tag),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ans == QMessageBox::Yes) {
            DesktopServices::openUrl(QUrl(htmlUrl.isEmpty() ? (b.ghUrl + QStringLiteral("/releases")) : htmlUrl));
        }
    });
}
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    setWindowIcon(APPLICATION->logo());
    setWindowTitle(APPLICATION->applicationDisplayName());
#ifndef QT_NO_ACCESSIBILITY
    setAccessibleName(BuildConfig.LAUNCHER_DISPLAYNAME);
#endif

    // instance toolbar stuff
    {
        connect(ui->instanceToolBar, &QToolBar::orientationChanged, this, [this]() {
            ui->instanceToolBar->setOrientation(Qt::Vertical);
        });

        changeIconButton = new LabeledToolButton(this);
        changeIconButton->setObjectName(QStringLiteral("changeIconButton"));
        changeIconButton->setIcon(QIcon::fromTheme("news"));
        changeIconButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        connect(changeIconButton, &QToolButton::clicked, this, &MainWindow::on_actionChangeInstIcon_triggered);
        ui->instanceToolBar->insertWidgetBefore(ui->actionLaunchInstance, changeIconButton);

        renameButton = new LabeledToolButton(this);
        renameButton->setObjectName(QStringLiteral("renameButton"));
        renameButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        connect(renameButton, &QToolButton::clicked, this, &MainWindow::on_actionRenameInstance_triggered);
        ui->instanceToolBar->insertWidgetBefore(ui->actionLaunchInstance, renameButton);

        ui->instanceToolBar->insertSeparator(ui->actionLaunchInstance);

        const auto setting_name = QString("WideBarVisibility_%1").arg(ui->instanceToolBar->objectName());
        instanceToolbarSetting = APPLICATION->settings()->getOrRegisterSetting(setting_name);

        ui->instanceToolBar->setVisibilityState(QByteArray::fromBase64(instanceToolbarSetting->get().toString().toUtf8()));

        ui->instanceToolBar->addContextMenuAction(ui->newsToolBar->toggleViewAction());
ui->instanceToolBar->addContextMenuAction(ui->instanceToolBar->toggleViewAction());
ui->instanceToolBar->addContextMenuAction(ui->actionToggleStatusBar);
ui->instanceToolBar->addContextMenuAction(ui->actionLockToolbars);
}
// set the menu for the folders help, accounts, and export tool buttons
{
auto foldersMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionFoldersButton));
ui->actionFoldersButton->setMenu(ui->foldersMenu);
foldersMenuButton->setPopupMode(QToolButton::InstantPopup);
helpMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionHelpButton));
auto* customHelpMenu = new QMenu(this);
customHelpMenu->addActions(ui->helpMenu->actions());
customHelpMenu->removeAction(ui->actionCheckUpdate);
customHelpMenu->addSeparator();
for (const auto& b : getBranches()) {
const QIcon bIcon = makeOfflineLauncherIcon(b.tabIndex);
auto* sub = customHelpMenu->addMenu(bIcon, b.title);
auto* subHelp = ui->helpMenu->addMenu(bIcon, b.title);
QAction* aNews1 = sub->addAction(bIcon, tr("Новости и релизы (%1)").arg(b.title));
QAction* aNews2 = subHelp->addAction(bIcon, tr("Новости и релизы (%1)").arg(b.title));
aNews1->setData(b.tabIndex);
aNews2->setData(b.tabIndex);
connect(aNews1, &QAction::triggered, this, &MainWindow::on_actionMoreNews_triggered);
connect(aNews2, &QAction::triggered, this, &MainWindow::on_actionMoreNews_triggered);
QAction* aGh1 = sub->addAction(tr("GitHub (%1)").arg(b.title));
QAction* aGh2 = subHelp->addAction(tr("GitHub (%1)").arg(b.title));
aGh1->setData(b.ghUrl);
aGh2->setData(b.ghUrl);
connect(aGh1, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
connect(aGh2, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
QAction* aDis1 = sub->addAction(tr("Discord (%1)").arg(b.title));
QAction* aDis2 = subHelp->addAction(tr("Discord (%1)").arg(b.title));
aDis1->setData(b.discordUrl);
aDis2->setData(b.discordUrl);
connect(aDis1, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
connect(aDis2, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
QAction* aWiki1 = sub->addAction(tr("Wiki (%1)").arg(b.title));
QAction* aWiki2 = subHelp->addAction(tr("Wiki (%1)").arg(b.title));
aWiki1->setData(b.wikiUrl);
aWiki2->setData(b.wikiUrl);
connect(aWiki1, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
connect(aWiki2, &QAction::triggered, this, &MainWindow::on_actionOpenWiki_triggered);
QAction* aUpd1 = sub->addAction(bIcon, tr("Обновить %1").arg(b.title));
QAction* aUpd2 = subHelp->addAction(bIcon, tr("Обновить %1").arg(b.title));
aUpd1->setData(b.tabIndex);
aUpd2->setData(b.tabIndex);
connect(aUpd1, &QAction::triggered, this, &MainWindow::checkForUpdates);
connect(aUpd2, &QAction::triggered, this, &MainWindow::checkForUpdates);
}
ui->actionHelpButton->setMenu(customHelpMenu);
helpMenuButton->setPopupMode(QToolButton::InstantPopup);
auto accountMenuButton = dynamic_cast<QToolButton*>(ui->mainToolBar->widgetForAction(ui->actionAccountsButton));
accountMenuButton->setPopupMode(QToolButton::InstantPopup);
auto exportInstanceMenu = new QMenu(this);
exportInstanceMenu->addAction(ui->actionExportInstanceZip);
exportInstanceMenu->addAction(ui->actionExportInstanceMrPack);
exportInstanceMenu->addAction(ui->actionExportInstanceFlamePack);
ui->actionExportInstance->setMenu(exportInstanceMenu);
}
// hide, disable and show stuff
{
ui->actionReportBug->setVisible(!BuildConfig.BUG_TRACKER_URL.isEmpty());
ui->actionMATRIX->setVisible(!BuildConfig.MATRIX_URL.isEmpty());
ui->actionDISCORD->setVisible(!BuildConfig.DISCORD_URL.isEmpty());
ui->actionREDDIT->setVisible(!BuildConfig.SUBREDDIT_URL.isEmpty());
ui->actionCheckUpdate->setVisible(APPLICATION->updaterEnabled());
#ifndef Q_OS_MAC
ui->actionAddToPATH->setVisible(false);
#endif
ui->instanceToolBar->setEnabled(false);
setInstanceActionsEnabled(false);
if (qgetenv("XDG_CURRENT_DESKTOP") == "gamescope") {
ui->mainToolBar->addAction(ui->actionCloseWindow);
}
ui->actionViewJavaFolder->setEnabled(BuildConfig.JAVA_DOWNLOADER_ENABLED);
}
{
connect(ui->actionViewLog, &QAction::triggered, APPLICATION, &Application::showLogWindow);
}
ui->viewMenu->addAction(ui->instanceToolBar->toggleViewAction());
ui->viewMenu->addAction(ui->newsToolBar->toggleViewAction());
updateThemeMenu();
updateMainToolBar();
setUnifiedTitleAndToolBarOnMac(true);
// Global shortcuts
{
ui->actionAddInstance->setShortcut(QKeySequence::New);
ui->actionSettings->setShortcut(QKeySequence::Preferences);
ui->actionUndoTrashInstance->setShortcut(QKeySequence::Undo);
ui->actionDeleteInstance->setShortcuts({ QKeySequence(tr("Backspace")), QKeySequence::Delete });
ui->actionCloseWindow->setShortcut(QKeySequence::Close);
connect(ui->actionCloseWindow, &QAction::triggered, APPLICATION, &Application::closeCurrentWindow);
auto q = new QShortcut(QKeySequence::Quit, this);
connect(q, &QShortcut::activated, APPLICATION, &Application::quit);
}
// Konami Code
{
secretEventFilter = new KonamiCode(this);
connect(secretEventFilter, &KonamiCode::triggered, this, &MainWindow::konamiTriggered);
}
// Add the news label to the news toolbar (all 3 launchers with offline icons)
{
m_newsChecker.reset(new NewsChecker(APPLICATION->network(), BuildConfig.NEWS_RSS_URL));
newsLabel = new QToolButton();
newsLabel->setIcon(APPLICATION->logo());
newsLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
newsLabel->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
newsLabel->setFocusPolicy(Qt::NoFocus);
newsLabel->setProperty("branchTab", 0);
ui->newsToolBar->insertWidget(ui->actionMoreNews, newsLabel);
auto* tickerList = new QStringList();
auto* tickerTabs = new QList<int>();
tickerList->append(QStringLiteral("[BetterPrismLauncher] v1.1.0"));
tickerTabs->append(0);
tickerList->append(QStringLiteral("[PrismLauncher] Official Releases & News"));
tickerTabs->append(1);
tickerList->append(QStringLiteral("[PineconeMC] Archive & Legacy Fork"));
tickerTabs->append(2);
auto* tickerIdx = new int(0);
auto* tickerTimer = new QTimer(this);
connect(tickerTimer, &QTimer::timeout, this, [this, tickerList, tickerTabs, tickerIdx]() {
if (tickerList->isEmpty())
return;
if (*tickerIdx >= tickerList->size())
*tickerIdx = 0;
const int tab = tickerTabs->at(*tickerIdx);
newsLabel->setText(tickerList->at(*tickerIdx));
newsLabel->setIcon(makeOfflineLauncherIcon(tab));
newsLabel->setProperty("branchTab", tab);
*tickerIdx = (*tickerIdx + 1) % tickerList->size();
});
tickerTimer->start(7000);
auto* newsNam = new QNetworkAccessManager(this);
auto* clearedDefaults = new bool(false);
for (const auto& b : getBranches()) {
QNetworkRequest req{ QUrl(b.feedUrl) };
req.setHeader(QNetworkRequest::UserAgentHeader, BuildConfig.USER_AGENT);
req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
auto* reply = newsNam->get(req);
const int tabIdx = b.tabIndex;
const QString srcTitle = b.title;
connect(reply, &QNetworkReply::finished, this, [this, reply, tabIdx, srcTitle, tickerList, tickerTabs, clearedDefaults]() {
reply->deleteLater();
if (reply->error() != QNetworkReply::NoError)
return;
QXmlStreamReader xml(reply->readAll());
bool inItem = false;
while (!xml.atEnd()) {
xml.readNext();
if (xml.isStartElement() && (xml.name() == QStringLiteral("item") || xml.name() == QStringLiteral("entry"))) {
inItem = true;
} else if (inItem && xml.isStartElement() && xml.name() == QStringLiteral("title")) {
const QString title = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
if (!title.isEmpty()) {
if (!*clearedDefaults) {
tickerList->clear();
tickerTabs->clear();
*clearedDefaults = true;
}
tickerList->append(QString("[%1] %2").arg(srcTitle, title));
tickerTabs->append(tabIdx);
if (tickerList->size() == 1) {
newsLabel->setText(tickerList->at(0));
newsLabel->setIcon(makeOfflineLauncherIcon(tabIdx));
newsLabel->setProperty("branchTab", tabIdx);
}
break;
}
}
}
});
}
newsLabel->setText(tickerList->at(0));
newsLabel->setIcon(makeOfflineLauncherIcon(0));
newsLabel->setEnabled(true);
ui->actionMoreNews->setVisible(true);
connect(newsLabel, &QAbstractButton::clicked, this, &MainWindow::newsButtonClicked);
}
// Create the instance list widget
{
view = new InstanceView(ui->centralWidget);
view->setSelectionMode(QAbstractItemView::SingleSelection);
auto delegate = new ListViewDelegate(this);
view->setItemDelegate(delegate);
view->setFrameShape(QFrame::NoFrame);
view->setAttribute(Qt::WA_MacShowFocusRect, false);
connect(delegate, &ListViewDelegate::textChanged, this, [this](QString before, QString after) {
if (auto newRoot = askToUpdateInstanceDirName(m_selectedInstance, before, after, this); !newRoot.isEmpty()) {
auto oldID = m_selectedInstance->id();
auto newID = QFileInfo(newRoot).fileName();
QString origGroup(APPLICATION->instances()->getInstanceGroup(oldID));
if (!origGroup.isEmpty()) {
APPLICATION->instances()->setInstanceGroup(newID, origGroup);
}
}
});
view->installEventFilter(this);
view->setContextMenuPolicy(Qt::CustomContextMenu);
connect(view, &QWidget::customContextMenuRequested, this, &MainWindow::showInstanceContextMenu);
connect(view, &InstanceView::droppedURLs, this, &MainWindow::processURLs, Qt::QueuedConnection);
proxymodel = new InstanceProxyModel(this);
proxymodel->setSourceModel(APPLICATION->instances());
proxymodel->sort(0);
connect(proxymodel, &InstanceProxyModel::dataChanged, this, &MainWindow::instanceDataChanged);
view->setModel(proxymodel);
view->setSourceOfGroupCollapseStatus([](const QString& group) {
return APPLICATION->instances()->isGroupCollapsed(group);
});
connect(view, &InstanceView::groupStateChanged, APPLICATION->instances(), &InstanceList::on_GroupStateChanged);
ui->horizontalLayout->addWidget(view);
}
// The cat background
{
ui->actionCAT->setPriority(QAction::LowPriority);
bool cat_enable = APPLICATION->settings()->get("TheCat").toBool();
ui->actionCAT->setChecked(cat_enable);
connect(ui->actionCAT, &QAction::toggled, this, &MainWindow::onCatToggled);
connect(APPLICATION, &Application::currentCatChanged, this, &MainWindow::onCatChanged);
setCatBackground(cat_enable);
}
// Togglable status bar
{
bool statusBarVisible = APPLICATION->settings()->get("StatusBarVisible").toBool();
ui->actionToggleStatusBar->setChecked(statusBarVisible);
connect(ui->actionToggleStatusBar, &QAction::toggled, this, &MainWindow::setStatusBarVisibility);
setStatusBarVisibility(statusBarVisible);
}
// Lock toolbars
{
bool toolbarsLocked = APPLICATION->settings()->get("ToolbarsLocked").toBool();
ui->actionLockToolbars->setChecked(toolbarsLocked);
connect(ui->actionLockToolbars, &QAction::toggled, this, &MainWindow::lockToolbars);
lockToolbars(toolbarsLocked);
}
connect(view, &InstanceView::activated, this, &MainWindow::instanceActivated);
connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::instanceChanged);
connect(APPLICATION->icons(), &IconList::iconUpdated, this, &MainWindow::iconUpdated);
connect(APPLICATION->instances(), &InstanceList::dataIsInvalid, this, &MainWindow::selectionBad);
connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this, &MainWindow::instanceSelectRequest);
connect(APPLICATION, &Application::globalSettingsApplied, this, &MainWindow::globalSettingsClosed);
m_statusLeft = new QLabel(tr("No instance selected"), this);
m_statusCenter = new QLabel(tr("Total playtime: 0s"), this);
statusBar()->addPermanentWidget(m_statusLeft, 1);
statusBar()->addPermanentWidget(m_statusCenter, 0);
// Add "Minecraft Sites" and "manage accounts" button, right align
setupMinecraftSitesButton();
QWidget* spacer = new QWidget();
spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
ui->mainToolBar->insertWidget(ui->actionAccountsButton, spacer);
ui->accountsMenu->setStyleSheet("QMenu { menu-scrollable: 1; }");
repopulateAccountsMenu();
connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, &MainWindow::defaultAccountChanged);
connect(APPLICATION->accounts(), &AccountList::listActivityChanged, this, &MainWindow::defaultAccountChanged);
connect(APPLICATION->accounts(), &AccountList::listChanged, this, &MainWindow::defaultAccountChanged);
defaultAccountChanged();
if (APPLICATION->updaterEnabled()) {
bool updatesAllowed = APPLICATION->updatesAreAllowed();
updatesAllowedChanged(updatesAllowed);
connect(ui->actionCheckUpdate, &QAction::triggered, this, &MainWindow::checkForUpdates);
auto updater = APPLICATION->updater();
if (updater) {
connect(updater, &ExternalUpdater::canCheckForUpdatesChanged, this, &MainWindow::updatesAllowedChanged);
}
}
connect(ui->actionUndoTrashInstance, &QAction::triggered, this, &MainWindow::undoTrashInstance);
setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());
view->setFocus();
retranslateUi();
}
#ifndef Q_OS_MAC
void MainWindow::keyReleaseEvent(QKeyEvent* event)
{
if (event->key() == Qt::Key_Alt && !APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool())
ui->menuBar->setVisible(!ui->menuBar->isVisible());
else
QMainWindow::keyReleaseEvent(event);
}
#endif
void MainWindow::retranslateUi()
{
if (m_selectedInstance) {
m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
} else {
m_statusLeft->setText(tr("No instance selected"));
}
ui->retranslateUi(this);
MinecraftAccountPtr defaultAccount = APPLICATION->accounts()->defaultAccount();
if (defaultAccount) {
auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
ui->actionAccountsButton->setText(profileLabel);
}
changeIconButton->setToolTip(ui->actionChangeInstIcon->toolTip());
renameButton->setToolTip(ui->actionRenameInstance->toolTip());
if (helpMenuButton->toolTip().contains("%1"))
helpMenuButton->setToolTip(helpMenuButton->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
for (auto action : ui->helpMenu->actions()) {
if (action->text().contains("%1"))
action->setText(action->text().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
if (action->toolTip().contains("%1"))
action->setToolTip(action->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
}
}
MainWindow::~MainWindow() {}
QMenu* MainWindow::createPopupMenu()
{
QMenu* filteredMenu = QMainWindow::createPopupMenu();
filteredMenu->removeAction(ui->mainToolBar->toggleViewAction());
filteredMenu->addAction(ui->actionToggleStatusBar);
filteredMenu->addAction(ui->actionLockToolbars);
return filteredMenu;
}
void MainWindow::setStatusBarVisibility(bool state)
{
statusBar()->setVisible(state);
APPLICATION->settings()->set("StatusBarVisible", state);
}
void MainWindow::lockToolbars(bool state)
{
ui->mainToolBar->setMovable(!state);
ui->instanceToolBar->setMovable(!state);
ui->newsToolBar->setMovable(!state);
APPLICATION->settings()->set("ToolbarsLocked", state);
}
void MainWindow::konamiTriggered()
{
QString gradient =
" stop:0 rgba(125, 0, 0, 255), stop:0.166 rgba(125, 125, 0, 255), stop:0.333 rgba(0, 125, 0, 255), stop:0.5 rgba(0, 125, 125, "
"255), stop:0.666 rgba(0, 0, 125, 255), stop:0.833 rgba(125, 0, 125, 255), stop:1 rgba(125, 0, 0, 255));";
QString stylesheet = "background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:0," + gradient;
if (ui->mainToolBar->styleSheet() == stylesheet) {
ui->mainToolBar->setStyleSheet("");
ui->instanceToolBar->setStyleSheet("");
ui->centralWidget->setStyleSheet("");
ui->newsToolBar->setStyleSheet("");
ui->statusBar->setStyleSheet("");
} else {
ui->mainToolBar->setStyleSheet(stylesheet);
ui->instanceToolBar->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:0, y2:1," + gradient);
ui->centralWidget->setStyleSheet("background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:1," + gradient);
ui->newsToolBar->setStyleSheet(stylesheet);
ui->statusBar->setStyleSheet(stylesheet);
}
}
void MainWindow::showInstanceContextMenu(const QPoint& pos)
{
QList<QAction*> actions;
QAction* actionSep = new QAction("", this);
actionSep->setSeparator(true);
bool onInstance = view->indexAt(pos).isValid();
if (onInstance) {
actions = ui->fileMenu->actions();
actions.removeFirst();
actions.removeLast();
actions.removeLast();
actions.prepend(ui->actionChangeInstIcon);
actions.prepend(ui->actionRenameInstance);
actions.prepend(actionSep);
QAction* actionVoid = new QAction(m_selectedInstance->name(), this);
actionVoid->setEnabled(false);
actions.prepend(actionVoid);
} else {
auto group = view->groupNameAt(pos);
QAction* actionVoid = new QAction(group.isNull() ? BuildConfig.LAUNCHER_DISPLAYNAME : group, this);
actionVoid->setEnabled(false);
QAction* actionCreateInstance = new QAction(tr("&Create instance"), this);
actionCreateInstance->setToolTip(ui->actionAddInstance->toolTip());
if (!group.isNull()) {
QVariantMap instance_action_data;
instance_action_data["group"] = group;
actionCreateInstance->setData(instance_action_data);
}
connect(actionCreateInstance, &QAction::triggered, this, &MainWindow::on_actionAddInstance_triggered);
actions.prepend(actionSep);
actions.prepend(actionVoid);
actions.append(actionCreateInstance);
if (!group.isNull()) {
QAction* actionDeleteGroup = new QAction(tr("&Delete group"), this);
connect(actionDeleteGroup, &QAction::triggered, this, [this, group]() { deleteGroup(group); });
actions.append(actionDeleteGroup);
QAction* actionRenameGroup = new QAction(tr("&Rename group"), this);
connect(actionDeleteGroup, &QAction::triggered, this, [this, group]() { deleteGroup(group); });
actions.append(actionRenameGroup);
}
}
QMenu myMenu;
myMenu.addActions(actions);
myMenu.exec(view->mapToGlobal(pos));
}
void MainWindow::updateMainToolBar()
{
ui->menuBar->setVisible(APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool());
ui->mainToolBar->setVisible(ui->menuBar->isNativeMenuBar() || !APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool());
ui->actionCAT->setVisible(APPLICATION->settings()->get("CatButtonVisible").toBool());
}
void MainWindow::updateLaunchButton()
{
QMenu* launchMenu = ui->actionLaunchInstance->menu();
if (launchMenu)
launchMenu->clear();
else
launchMenu = new QMenu(this);
if (m_selectedInstance)
m_selectedInstance->populateLaunchMenu(launchMenu);
ui->actionLaunchInstance->setMenu(launchMenu);
}
void MainWindow::updateThemeMenu()
{
QMenu* themeMenu = ui->actionChangeTheme->menu();
if (themeMenu) {
themeMenu->clear();
} else {
themeMenu = new QMenu(this);
}
auto themes = APPLICATION->themeManager()->getValidApplicationThemes();
QActionGroup* themesGroup = new QActionGroup(this);
for (auto* theme : themes) {
QAction* themeAction = themeMenu->addAction(theme->name());
themeAction->setCheckable(true);
if (APPLICATION->settings()->get("ApplicationTheme").toString() == theme->id()) {
themeAction->setChecked(true);
}
themeAction->setActionGroup(themesGroup);
connect(themeAction, &QAction::triggered, this, [theme]() {
APPLICATION->themeManager()->setApplicationTheme(theme->id());
APPLICATION->settings()->set("ApplicationTheme", theme->id());
});
}
ui->actionChangeTheme->setMenu(themeMenu);
}
void MainWindow::repopulateAccountsMenu()
{
ui->accountsMenu->clear();
QMenu* accountsButtonMenu = ui->actionAccountsButton->menu();
if (accountsButtonMenu) {
accountsButtonMenu->clear();
} else {
accountsButtonMenu = new QMenu(this);
ui->actionAccountsButton->setMenu(accountsButtonMenu);
}
auto accounts = APPLICATION->accounts();
MinecraftAccountPtr defaultAccount = accounts->defaultAccount();
bool canChangeSkin = defaultAccount && (defaultAccount->accountType() == AccountType::MSA) && !defaultAccount->isActive();
ui->actionManageSkins->setEnabled(canChangeSkin);
if (defaultAccount && ui->actionAccountsButton) {
auto profileLabel = profileInUseFilter(defaultAccount->displayName(), defaultAccount->isInUse());
ui->actionAccountsButton->setText(profileLabel);
}
QActionGroup* accountsGroup = new QActionGroup(this);
if (accounts->count() <= 0) {
ui->actionNoAccountsAdded->setEnabled(false);
ui->accountsMenu->addAction(ui->actionNoAccountsAdded);
} else {
for (int i = 0; i < accounts->count(); i++) {
MinecraftAccountPtr account = accounts->at(i);
auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
QAction* action = new QAction(profileLabel, this);
action->setData(i);
action->setCheckable(true);
action->setActionGroup(accountsGroup);
if (defaultAccount == account) {
action->setChecked(true);
}
auto face = account->getFace();
action->setIcon(!face.isNull() ? face : QIcon::fromTheme("noaccount"));
if (i < 9) {
action->setShortcut(QKeySequence(tr("Ctrl+%1").arg(i + 1)));
}
ui->accountsMenu->addAction(action);
connect(action, &QAction::triggered, this, &MainWindow::changeActiveAccount);
}
}
ui->accountsMenu->addSeparator();
ui->actionNoDefaultAccount->setData(-1);
ui->actionNoDefaultAccount->setChecked(!defaultAccount);
ui->actionNoDefaultAccount->setActionGroup(accountsGroup);
ui->accountsMenu->addAction(ui->actionNoDefaultAccount);
connect(ui->actionNoDefaultAccount, &QAction::triggered, this, &MainWindow::changeActiveAccount);
ui->accountsMenu->addSeparator();
ui->accountsMenu->addAction(ui->actionManageSkins);
ui->accountsMenu->addAction(ui->actionManageAccounts);
accountsButtonMenu->addActions(ui->accountsMenu->actions());
}
void MainWindow::updatesAllowedChanged(bool allowed)
{
if (!APPLICATION->updaterEnabled()) {
return;
}
ui->actionCheckUpdate->setEnabled(allowed);
}
void MainWindow::changeActiveAccount()
{
QAction* sAction = (QAction*)sender();
if (sAction->data().typeId() != QMetaType::Int)
return;
QVariant action_data = sAction->data();
bool valid = false;
int index = action_data.toInt(&valid);
if (!valid) {
index = -1;
}
auto accounts = APPLICATION->accounts();
accounts->setDefaultAccount(index == -1 ? nullptr : accounts->at(index));
defaultAccountChanged();
}
void MainWindow::defaultAccountChanged()
{
repopulateAccountsMenu();
MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();
if (account && account->profileName() != "") {
auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
ui->actionAccountsButton->setText(profileLabel);
auto face = account->getFace();
ui->actionAccountsButton->setIcon(!face.isNull() ? face : QIcon::fromTheme("noaccount"));
return;
}
ui->actionAccountsButton->setIcon(QIcon::fromTheme("noaccount"));
ui->actionAccountsButton->setText(tr("Accounts"));
}
bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
if (obj == view && ev->type() == QEvent::KeyPress) {
secretEventFilter->input(ev);
QKeyEvent* keyEvent = static_cast<QKeyEvent*>(ev);
switch (keyEvent->key()) {
case Qt::Key_Delete:
on_actionDeleteInstance_triggered();
return true;
case Qt::Key_F5:
refreshInstances();
return true;
case Qt::Key_F2:
on_actionRenameInstance_triggered();
return true;
default:
break;
}
}
return QMainWindow::eventFilter(obj, ev);
}
void MainWindow::updateNewsLabel()
{
newsLabel->setEnabled(true);
ui->actionMoreNews->setVisible(true);
}
void MainWindow::onCatToggled(bool state)
{
setCatBackground(state);
APPLICATION->settings()->set("TheCat", state);
}
void MainWindow::setCatBackground(bool enabled)
{
view->setPaintCat(enabled);
view->viewport()->repaint();
}
void MainWindow::runModalTask(Task* task)
{
connect(task, &Task::failed, this, [this](QString reason) {
CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
});
connect(task, &Task::succeeded, this, [this, task]() {
QStringList warnings = task->warnings();
if (warnings.count()) {
CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
}
});
connect(task, &Task::aborted, this, [this]() {
CustomMessageBox::selectable(this, tr("Task aborted"), tr("The task has been aborted by the user."), QMessageBox::Information)
->show();
});
ProgressDialog loadDialog(this);
loadDialog.setSkipButton(true, tr("Abort"));
loadDialog.execWithTask(task);
}
void MainWindow::instanceFromInstanceTask(InstanceTask* rawTask)
{
unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(rawTask));
runModalTask(task.get());
}
void MainWindow::on_actionCopyInstance_triggered()
{
if (!m_selectedInstance)
return;
CopyInstanceDialog copyInstDlg(m_selectedInstance, this);
if (!copyInstDlg.exec())
return;
auto copyTask = new InstanceCopyTask(m_selectedInstance, copyInstDlg.getChosenOptions());
copyTask->setName(copyInstDlg.instName());
copyTask->setGroup(copyInstDlg.instGroup());
copyTask->setIcon(copyInstDlg.iconKey());
unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(copyTask));
runModalTask(task.get());
}
void MainWindow::addInstance(const QString& url, const QMap<QString, QString>& extra_info)
{
QString groupName;
do {
QObject* obj = sender();
if (!obj)
break;
QAction* action = qobject_cast<QAction*>(obj);
if (!action)
break;
auto map = action->data().toMap();
if (!map.contains("group"))
break;
groupName = map["group"].toString();
} while (0);
if (groupName.isEmpty()) {
groupName = APPLICATION->settings()->get("LastUsedGroupForNewInstance").toString();
}
NewInstanceDialog newInstDlg(groupName, url, extra_info, this);
if (!newInstDlg.exec())
return;
APPLICATION->settings()->set("LastUsedGroupForNewInstance", newInstDlg.instGroup());
InstanceTask* creationTask = newInstDlg.extractTask();
if (creationTask) {
instanceFromInstanceTask(creationTask);
}
}
void MainWindow::on_actionAddInstance_triggered()
{
addInstance();
}
void MainWindow::processURLs(QList<QUrl> urls)
{
for (auto& url : urls) {
if (url.isEmpty() || url.toString().trimmed().isEmpty())
continue;
if (url.scheme().isEmpty())
url.setScheme("file");
ModPlatform::IndexedVersion version;
QMap<QString, QString> extra_info;
QUrl local_url;
if (!url.isLocalFile()) {
const bool isExternalURLImport = (url.host().toLower() == "import") || (url.path().startsWith("/import", Qt::CaseInsensitive));
QUrl dl_url;
if (url.scheme() == "curseforge" || (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && url.host() == "install")) {
QUrlQuery query(url);
if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && query.queryItemValue("platform").toLower() != "curseforge") {
continue;
}
if (query.allQueryItemValues("addonId").isEmpty() || query.allQueryItemValues("fileId").isEmpty()) {
continue;
}
auto addonId = query.allQueryItemValues("addonId")[0];
auto fileId = query.allQueryItemValues("fileId")[0];
extra_info.insert("pack_id", addonId);
extra_info.insert("pack_version_id", fileId);
auto api = FlameAPI();
auto [job, array] = api.getFile(addonId, fileId);
connect(job.get(), &Task::failed, this, [this](QString reason) {
CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
});
connect(job.get(), &Task::succeeded, this, [array, &dl_url, &version]() {
auto doc = Json::requireDocument(*array);
auto data = doc.object()["data"].toObject();
version = FlameMod::loadIndexedPackVersion(data);
dl_url = QUrl(version.downloadUrl);
});
ProgressDialog dlUrlDialod(this);
dlUrlDialod.setSkipButton(true, tr("Abort"));
dlUrlDialod.execWithTask(job.get());
} else if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && !isExternalURLImport) {
QVariantMap receivedData;
const QUrlQuery query(url.query());
const auto items = query.queryItems();
for (auto it = items.begin(), end = items.end(); it != end; ++it)
receivedData.insert(it->first, it->second);
emit APPLICATION->oauthReplyRecieved(receivedData);
continue;
} else if ((url.scheme() == "prismlauncher" || url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) && isExternalURLImport) {
QUrlQuery query(url);
QString encodedTarget = query.queryItemValue("url");
if (encodedTarget.isEmpty())
continue;
QUrl target = QUrl::fromUserInput(QUrl::fromPercentEncoding(encodedTarget.toUtf8()).trimmed());
if (!target.isValid() || (target.scheme() != "https" && target.scheme() != "http"))
continue;
dl_url = target;
} else {
dl_url = url;
}
if (!dl_url.isValid())
continue;
const QString path = dl_url.host() + '/' + dl_url.path();
auto entry = APPLICATION->metacache()->resolveEntry("general", path);
entry->setStale(true);
auto dl_job = unique_qobject_ptr<NetJob>(new NetJob(tr("Modpack download"), APPLICATION->network()));
dl_job->addNetAction(Net::ApiDownload::makeCached(dl_url, entry));
auto archivePath = entry->getFullPath();
bool dl_success = false;
connect(dl_job.get(), &Task::failed, this, [this](QString reason) {
CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
});
connect(dl_job.get(), &Task::succeeded, this, [&dl_success]() { dl_success = true; });
ProgressDialog dlUrlDialod(this);
dlUrlDialod.setSkipButton(true, tr("Abort"));
dlUrlDialod.execWithTask(dl_job.get());
if (!dl_success)
continue;
local_url = QUrl::fromLocalFile(archivePath);
} else {
local_url = url;
}
auto localFileName = QDir::toNativeSeparators(local_url.toLocalFile());
QFileInfo localFileInfo(localFileName);
if (localFileName.isEmpty() || !localFileInfo.exists())
continue;
auto type = ResourceUtils::identify(localFileInfo);
if (ModPlatform::ResourceTypeUtils::VALID_RESOURCES.count(type) == 0) {
addInstance(local_url.toString(), extra_info);
continue;
}
if (APPLICATION->instances()->count() <= 0)
continue;
ImportResourceDialog dlg(localFileName, type, this);
if (dlg.exec() != QDialog::Accepted)
continue;
auto inst = APPLICATION->instances()->getInstanceById(dlg.selectedInstanceKey);
auto minecraftInst = dynamic_cast<MinecraftInstance*>(inst);
switch (type) {
case ModPlatform::ResourceType::ResourcePack:
minecraftInst->resourcePackList()->installResourceWithFlameMetadata(localFileName, version);
break;
case ModPlatform::ResourceType::TexturePack:
minecraftInst->texturePackList()->installResourceWithFlameMetadata(localFileName, version);
break;
case ModPlatform::ResourceType::Mod:
minecraftInst->loaderModList()->installResourceWithFlameMetadata(localFileName, version);
break;
case ModPlatform::ResourceType::ShaderPack:
minecraftInst->shaderPackList()->installResourceWithFlameMetadata(localFileName, version);
break;
case ModPlatform::ResourceType::World:
minecraftInst->worldList()->installWorld(localFileInfo);
break;
default:
break;
}
}
}
void MainWindow::on_actionREDDIT_triggered() { DesktopServices::openUrl(QUrl(BuildConfig.SUBREDDIT_URL)); }
void MainWindow::on_actionDISCORD_triggered() { DesktopServices::openUrl(QUrl(BuildConfig.DISCORD_URL)); }
void MainWindow::on_actionMATRIX_triggered() { DesktopServices::openUrl(QUrl(BuildConfig.MATRIX_URL)); }
void MainWindow::on_actionChangeInstIcon_triggered()
{
if (!m_selectedInstance)
return;
IconPickerDialog dlg(this);
dlg.execWithSelection(m_selectedInstance->iconKey());
if (dlg.result() == QDialog::Accepted) {
m_selectedInstance->setIconKey(dlg.selectedIconKey);
auto icon = APPLICATION->icons()->getIcon(dlg.selectedIconKey);
ui->actionChangeInstIcon->setIcon(icon);
changeIconButton->setIcon(icon);
}
}
void MainWindow::iconUpdated(QString icon)
{
if (icon == m_currentInstIcon) {
auto new_icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
ui->actionChangeInstIcon->setIcon(new_icon);
changeIconButton->setIcon(new_icon);
}
}
void MainWindow::updateInstanceToolIcon(QString new_icon)
{
m_currentInstIcon = new_icon;
auto icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
ui->actionChangeInstIcon->setIcon(icon);
changeIconButton->setIcon(icon);
}
void MainWindow::setSelectedInstanceById(const QString& id)
{
if (id.isNull())
return;
const QModelIndex index = APPLICATION->instances()->getInstanceIndexById(id);
if (index.isValid()) {
QModelIndex selectionIndex = proxymodel->mapFromSource(index);
view->selectionModel()->setCurrentIndex(selectionIndex, QItemSelectionModel::ClearAndSelect);
updateStatusCenter();
}
}
void MainWindow::on_actionChangeInstGroup_triggered()
{
if (!m_selectedInstance)
return;
InstanceId instId = m_selectedInstance->id();
QString src(APPLICATION->instances()->getInstanceGroup(instId));
QStringList groups = APPLICATION->instances()->getGroups();
groups.prepend("");
int index = groups.indexOf(src);
bool ok = false;
QString dst = QInputDialog::getItem(this, tr("Group name"), tr("Enter a new group name."), groups, index, true, &ok);
dst = dst.simplified();
if (ok) {
APPLICATION->instances()->setInstanceGroup(instId, dst);
}
}
void MainWindow::deleteGroup(QString group)
{
const int reply = QMessageBox::question(this, tr("Delete group"), tr("Are you sure you want to delete the group '%1'?").arg(group),
QMessageBox::Yes | QMessageBox::No);
if (reply == QMessageBox::Yes)
APPLICATION->instances()->deleteGroup(group);
}
void MainWindow::renameGroup(QString group)
{
QString name = QInputDialog::getText(this, tr("Rename group"), tr("Enter a new group name."), QLineEdit::Normal, group);
name = name.simplified();
if (name.isNull() || name == group)
return;
const bool empty = name.isEmpty();
const bool duplicate = APPLICATION->instances()->getGroups().contains(name, Qt::CaseInsensitive) && group.toLower() != name.toLower();
if (empty || duplicate) {
QMessageBox::warning(this, tr("Cannot rename group"), empty ? tr("Cannot set empty name.") : tr("Group already exists."));
return;
}
APPLICATION->instances()->renameGroup(group, name);
}
void MainWindow::undoTrashInstance()
{
if (!APPLICATION->instances()->undoTrashInstance())
QMessageBox::warning(this, tr("Failed to undo trashing instance"), tr("Some instances could not be restored."));
ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
}
void MainWindow::on_actionViewLauncherRootFolder_triggered() { DesktopServices::openPath("."); }
void MainWindow::on_actionViewInstanceFolder_triggered() { DesktopServices::openPath(APPLICATION->settings()->get("InstanceDir").toString()); }
void MainWindow::on_actionViewCentralModsFolder_triggered() { DesktopServices::openPath(APPLICATION->settings()->get("CentralModsDir").toString(), true); }
void MainWindow::on_actionViewSkinsFolder_triggered() { DesktopServices::openPath(APPLICATION->settings()->get("SkinsDir").toString(), true); }
void MainWindow::on_actionViewIconThemeFolder_triggered() { DesktopServices::openPath(APPLICATION->themeManager()->getIconThemesFolder().path(), true); }
void MainWindow::on_actionViewWidgetThemeFolder_triggered() { DesktopServices::openPath(APPLICATION->themeManager()->getApplicationThemesFolder().path(), true); }
void MainWindow::on_actionViewCatPackFolder_triggered() { DesktopServices::openPath(APPLICATION->themeManager()->getCatPacksFolder().path(), true); }
void MainWindow::on_actionViewIconsFolder_triggered() { DesktopServices::openPath(APPLICATION->icons()->getDirectory(), true); }
void MainWindow::on_actionViewLogsFolder_triggered() { DesktopServices::openPath("logs", true); }
void MainWindow::on_actionViewJavaFolder_triggered() { DesktopServices::openPath(APPLICATION->javaPath(), true); }
void MainWindow::refreshInstances() { APPLICATION->instances()->loadList(); }
void MainWindow::checkForUpdates()
{
if (auto* act = qobject_cast<QAction*>(sender())) {
if (act->data().isValid()) {
const int tabIdx = act->data().toInt();
const auto branches = getBranches();
if (tabIdx >= 0 && tabIdx < branches.size()) {
triggerBranchReleaseCheck(this, branches.at(tabIdx));
return;
}
}
}
if (APPLICATION->updaterEnabled())
APPLICATION->triggerUpdateCheck();
}
void MainWindow::on_actionSettings_triggered() { APPLICATION->ShowGlobalSettings(this, "global-settings"); }
void MainWindow::globalSettingsClosed()
{
APPLICATION->instances()->loadList();
proxymodel->invalidate();
proxymodel->sort(0);
updateMainToolBar();
updateLaunchButton();
updateThemeMenu();
updateStatusCenter();
APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState().toBase64()));
update();
}
void MainWindow::on_actionEditInstance_triggered()
{
if (!m_selectedInstance)
return;
if (m_selectedInstance->canEdit()) {
APPLICATION->showInstanceWindow(m_selectedInstance);
} else {
CustomMessageBox::selectable(this, tr("Instance not editable"), tr("This instance is not editable."), QMessageBox::Critical)->show();
}
}
void MainWindow::on_actionManageSkins_triggered()
{
auto account = APPLICATION->accounts()->defaultAccount();
if (account && (account->accountType() == AccountType::MSA) && !account->isActive()) {
SkinManageDialog dialog(this, account);
dialog.exec();
}
}
void MainWindow::on_actionManageAccounts_triggered() { APPLICATION->ShowGlobalSettings(this, "accounts"); }
void MainWindow::on_actionReportBug_triggered() { DesktopServices::openUrl(QUrl(BuildConfig.BUG_TRACKER_URL)); }
void MainWindow::on_actionClearMetadata_triggered()
{
if (!APPLICATION->metacache()->evictAll()) {
CustomMessageBox::selectable(this, tr("Error"), tr("Metadata cache clear Failed!"), QMessageBox::Warning)->show();
}
APPLICATION->metacache()->SaveNow();
        refreshInstances();
    reloadMinecraftSites();
}
#ifdef Q_OS_MAC
void MainWindow::on_actionAddToPATH_triggered()
{
auto binaryPath = APPLICATION->applicationFilePath();
auto targetPath = QString("/usr/local/bin/%1").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
QStringList args;
args << "-e" << QString(R"(do shell script "mkdir -p /usr/local/bin && ln -sf '%1' '%2'" with administrator privileges)").arg(binaryPath, targetPath);
QProcess::execute("/usr/bin/osascript", args);
}
#endif
void MainWindow::on_actionOpenWiki_triggered()
{
if (auto* act = qobject_cast<QAction*>(sender())) {
const QString customUrl = act->data().toString();
if (!customUrl.isEmpty()) {
DesktopServices::openUrl(QUrl(customUrl));
return;
}
}
DesktopServices::openUrl(QUrl(BuildConfig.WIKI_URL));
}
void MainWindow::on_actionMoreNews_triggered()
{
int tab = 0;
if (auto* act = qobject_cast<QAction*>(sender())) {
if (act->data().isValid())
tab = act->data().toInt();
}
NewsDialog news_dialog(m_newsChecker->getNewsEntries(), this);
news_dialog.selectSourceTab(tab);
news_dialog.exec();
}
void MainWindow::newsButtonClicked()
{
const int tab = newsLabel ? newsLabel->property("branchTab").toInt() : 0;
NewsDialog news_dialog(m_newsChecker->getNewsEntries(), this);
news_dialog.selectSourceTab(tab);
news_dialog.exec();
}
void MainWindow::onCatChanged(int) { setCatBackground(APPLICATION->settings()->get("TheCat").toBool()); }
void MainWindow::on_actionAbout_triggered()
{
AboutDialog dialog(this);
dialog.exec();
}
void MainWindow::on_actionDeleteInstance_triggered()
{
if (!m_selectedInstance || m_selectedInstance->isRunning())
return;
auto id = m_selectedInstance->id();
auto response = CustomMessageBox::selectable(this, tr("Confirm Deletion"),
tr("Are you sure you want to delete \"%1\"?").arg(m_selectedInstance->name()),
QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
->exec();
if (response != QMessageBox::Yes || !checkLinkedInstances(id, this, tr("Deleting")))
return;
if (APPLICATION->instances()->trashInstance(id)) {
ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
} else {
APPLICATION->instances()->deleteInstance(id);
}
APPLICATION->settings()->set("SelectedInstance", QString());
selectionBad();
}
void MainWindow::on_actionExportInstanceZip_triggered()
{
if (m_selectedInstance) {
ExportInstanceDialog dlg(m_selectedInstance, this);
dlg.exec();
}
}
void MainWindow::on_actionExportInstanceMrPack_triggered()
{
if (auto instance = dynamic_cast<MinecraftInstance*>(m_selectedInstance)) {
ExportPackDialog dlg(instance, this);
dlg.exec();
}
}
void MainWindow::on_actionExportInstanceFlamePack_triggered()
{
if (auto instance = dynamic_cast<MinecraftInstance*>(m_selectedInstance)) {
ExportPackDialog dlg(instance, this, ModPlatform::ResourceProvider::FLAME);
dlg.exec();
}
}
void MainWindow::on_actionRenameInstance_triggered()
{
if (m_selectedInstance)
view->edit(view->currentIndex());
}
void MainWindow::on_actionViewSelectedInstFolder_triggered()
{
if (m_selectedInstance)
DesktopServices::openPath(QFileInfo(m_selectedInstance->instanceRoot()));
}
void MainWindow::closeEvent(QCloseEvent* event)
{
APPLICATION->settings()->set("MainWindowState", QString::fromUtf8(saveState().toBase64()));
APPLICATION->settings()->set("MainWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
instanceToolbarSetting->set(QString::fromUtf8(ui->instanceToolBar->getVisibilityState().toBase64()));
event->accept();
emit isClosing();
}
void MainWindow::changeEvent(QEvent* event)
{
if (event->type() == QEvent::LanguageChange)
retranslateUi();
QMainWindow::changeEvent(event);
}
void MainWindow::instanceActivated(QModelIndex index)
{
if (!index.isValid())
return;
if (BaseInstance* inst = APPLICATION->instances()->getInstanceById(index.data(InstanceList::InstanceIDRole).toString()))
activateInstance(inst);
}
void MainWindow::on_actionLaunchInstance_triggered()
{
if (m_selectedInstance && !m_selectedInstance->isRunning())
APPLICATION->launch(m_selectedInstance);
}
void MainWindow::activateInstance(BaseInstance* instance) { APPLICATION->launch(instance); }
void MainWindow::on_actionKillInstance_triggered()
{
if (m_selectedInstance && m_selectedInstance->isRunning())
APPLICATION->kill(m_selectedInstance);
}
void MainWindow::on_actionCreateInstanceShortcut_triggered()
{
if (!m_selectedInstance)
return;
CreateShortcutDialog shortcutDlg(m_selectedInstance, this);
if (shortcutDlg.exec())
shortcutDlg.createShortcut();
}
void MainWindow::taskEnd()
{
QObject* sender = QObject::sender();
if (sender == m_versionLoadTask)
m_versionLoadTask = nullptr;
sender->deleteLater();
}
void MainWindow::startTask(Task* task)
{
connect(task, &Task::succeeded, this, &MainWindow::taskEnd);
connect(task, &Task::failed, this, &MainWindow::taskEnd);
task->start();
}
void MainWindow::instanceChanged(const QModelIndex& current, [[maybe_unused]] const QModelIndex& previous)
{
if (!current.isValid()) {
APPLICATION->settings()->set("SelectedInstance", QString());
selectionBad();
return;
}
if (m_selectedInstance) {
disconnect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
disconnect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
}
QString id = current.data(InstanceList::InstanceIDRole).toString();
m_selectedInstance = APPLICATION->instances()->getInstanceById(id);
if (m_selectedInstance) {
ui->instanceToolBar->setEnabled(true);
setInstanceActionsEnabled(true);
ui->actionLaunchInstance->setEnabled(m_selectedInstance->canLaunch());
ui->actionKillInstance->setEnabled(m_selectedInstance->isRunning());
ui->actionExportInstance->setEnabled(m_selectedInstance->canExport());
renameButton->setText(m_selectedInstance->name());
m_statusLeft->setText(m_selectedInstance->getStatusbarDescription());
updateStatusCenter();
updateInstanceToolIcon(m_selectedInstance->iconKey());
updateLaunchButton();
APPLICATION->settings()->set("SelectedInstance", m_selectedInstance->id());
connect(m_selectedInstance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
connect(m_selectedInstance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
} else {
APPLICATION->settings()->set("SelectedInstance", QString());
selectionBad();
}
}
void MainWindow::instanceSelectRequest(QString id) { setSelectedInstanceById(id); }
void MainWindow::instanceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
{
auto current = view->selectionModel()->currentIndex();
if (QItemSelection(topLeft, bottomRight).contains(current))
instanceChanged(current, current);
}
void MainWindow::selectionBad()
{
m_selectedInstance = nullptr;
m_statusLeft->setText(tr("No instance selected"));
statusBar()->clearMessage();
ui->instanceToolBar->setEnabled(false);
setInstanceActionsEnabled(false);
updateLaunchButton();
renameButton->setText(tr("Rename Instance"));
updateInstanceToolIcon("grass");
setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());
}
void MainWindow::checkInstancePathForProblems()
{
QString instanceFolder = APPLICATION->settings()->get("InstanceDir").toString();
if (FS::checkProblemticPathJava(QDir(instanceFolder))) {
QMessageBox::warning(this, BuildConfig.LAUNCHER_DISPLAYNAME, tr("Your instance folder contains '!' which causes Java problems."));
}
}
void MainWindow::updateStatusCenter()
{
m_statusCenter->setVisible(APPLICATION->settings()->get("ShowGlobalGameTime").toBool());
int timePlayed = APPLICATION->instances()->getTotalPlayTime();
if (timePlayed > 0) {
m_statusCenter->setText(
tr("Total playtime: %1")
.arg(Time::prettifyDuration(timePlayed, APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())));
}
}
void MainWindow::setInstanceActionsEnabled(bool enabled)
{
ui->actionEditInstance->setEnabled(enabled);
ui->actionChangeInstGroup->setEnabled(enabled);
ui->actionViewSelectedInstFolder->setEnabled(enabled);
ui->actionExportInstance->setEnabled(enabled);
ui->actionDeleteInstance->setEnabled(enabled);
ui->actionCopyInstance->setEnabled(enabled);
ui->actionCreateInstanceShortcut->setEnabled(enabled);
}
void MainWindow::refreshCurrentInstance()
{
auto current = view->selectionModel()->currentIndex();
instanceChanged(current, current);
}
void MainWindow::setupMinecraftSitesButton()
{
    m_sitesButton = new QToolButton(this);
    m_sitesButton->setText(tr("Minecraft Sites"));
    m_sitesButton->setIcon(QIcon::fromTheme("wiki"));
    m_sitesButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    ui->mainToolBar->insertWidget(ui->actionAccountsButton, m_sitesButton);
    connect(m_sitesButton, &QToolButton::clicked, this, &MainWindow::reloadMinecraftSites);
}

void MainWindow::reloadMinecraftSites()
{
    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Minecraft Sites Catalog"));
    dlg->resize(760, 520);
    auto* mainLayout = new QVBoxLayout(dlg);
    auto* topLayout = new QHBoxLayout();
    auto* searchEdit = new QLineEdit(dlg);
    searchEdit->setPlaceholderText(tr("Search sites by name, category or URL..."));
    searchEdit->setClearButtonEnabled(true);
    auto* catCombo = new QComboBox(dlg);
    catCombo->addItem(tr("All Categories"), "");
    auto* refreshBtn = new QPushButton(tr("Refresh"), dlg);
    topLayout->addWidget(searchEdit, 2);
    topLayout->addWidget(catCombo, 1);
    topLayout->addWidget(refreshBtn);
    mainLayout->addLayout(topLayout);
    auto* listWidget = new QListWidget(dlg);
    mainLayout->addWidget(listWidget);

    struct SiteEntry {
        QString cat;
        QString name;
        QString url;
    };
    auto sitesData = std::make_shared<QList<SiteEntry>>();

    auto updateList = std::function<void()>(std::bind(
        [](QListWidget* list, QLineEdit* search, QComboBox* combo, std::shared_ptr<QList<SiteEntry>> entries) {
            list->clear();
            const QString query = search->text().trimmed().toLower();
            const QString selectedCat = combo->currentData().toString();
              for (const auto& s : *entries) {
                if (!selectedCat.isEmpty() && s.cat != selectedCat)
                    continue;
                if (!query.isEmpty() && !s.name.toLower().contains(query) && !s.url.toLower().contains(query) &&
                    !s.cat.toLower().contains(query))
                    continue;
                auto* item = new QListWidgetItem(QString("[%1] %2 — %3").arg(s.cat, s.name, s.url), list);
                item->setData(Qt::UserRole, s.url);
                item->setToolTip(QObject::tr("Double-click to open %1").arg(s.url));
            }
        },
        listWidget, searchEdit, catCombo, sitesData));

    auto loadData = std::function<void()>(std::bind(
        [](QDialog* d, QListWidget* list, QComboBox* combo, std::shared_ptr<QList<SiteEntry>> entries, std::function<void()> refreshFn) {
            list->clear();
            list->addItem(QObject::tr("Loading sites from metadata..."));
            auto* nam = new QNetworkAccessManager(d);
            QString baseUrl = BuildConfig.META_URL;
            if (!baseUrl.endsWith('/'))
                baseUrl += '/';
            QNetworkRequest req(QUrl(baseUrl + "sites/index.json"));
            req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
            auto* reply = nam->get(req);

            QObject::connect(reply, &QNetworkReply::finished, d, std::bind(
                [](QNetworkReply* rep, QNetworkAccessManager* manager, QListWidget* lst, QComboBox* cmb,
                   std::shared_ptr<QList<SiteEntry>> dt, std::function<void()> ref) {
                    rep->deleteLater();
                    manager->deleteLater();
                    dt->clear();

                    if (rep->error() != QNetworkReply::NoError) {
                        lst->clear();
                        lst->addItem(QObject::tr("Error loading sites: %1").arg(rep->errorString()));
                        return;
                    }

                    const auto doc = QJsonDocument::fromJson(rep->readAll());
                    const auto cats = doc.object()["categories"].toObject();
                    const QString currentCat = cmb->currentData().toString();
                    cmb->blockSignals(true);
                    cmb->clear();
                    cmb->addItem(QObject::tr("All Categories"), "");

                    for (const QString& catName : cats.keys()) {
                        cmb->addItem(catName, catName);
                        const auto arr = cats[catName].toArray();
                        for (const auto& val : arr) {
                            const auto obj = val.toObject();
                            dt->append({ catName, obj["name"].toString(), obj["url"].toString() });
                        }
                    }
                    int idx = cmb->findData(currentCat);
                    if (idx >= 0)
                        cmb->setCurrentIndex(idx);
                    cmb->blockSignals(false);
                    ref();
                },
                reply, nam, list, combo, entries, refreshFn));
        },
        dlg, listWidget, catCombo, sitesData, updateList));

    connect(searchEdit, &QLineEdit::textChanged, dlg, updateList);
    connect(catCombo, &QComboBox::currentIndexChanged, dlg, updateList);
    connect(refreshBtn, &QPushButton::clicked, dlg, loadData);
    connect(listWidget, &QListWidget::itemDoubleClicked, dlg, [](QListWidgetItem* item) {
        QString url = item->data(Qt::UserRole).toString();
        if (!url.isEmpty())
            DesktopServices::openUrl(QUrl(url));
    });

    loadData();
    dlg->show();
}

