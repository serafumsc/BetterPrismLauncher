// SPDX-License-Identifier: GPL-3.0-only
#include "CustomPage.h"
#include "ui_CustomPage.h"

#include <QDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTabBar>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "Filter.h"
#include "Version.h"
#include "meta/Index.h"
#include "meta/VersionList.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "net/Mode.h"
#include "ui/dialogs/NewInstanceDialog.h"

CustomPage::CustomPage(NewInstanceDialog* dialog, QWidget* parent) : QWidget(parent), dialog(dialog), ui(new Ui::CustomPage)
{
    ui->setupUi(this);
    connect(ui->versionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedVersion);
    filterChanged();

    connect(ui->versionSearchEdit, &QLineEdit::textChanged, this, &CustomPage::filterChanged);
    connect(ui->alphaFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->betaFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->snapshotFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->aprilFoolsFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->releaseFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->experimentsFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->betacraftFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->omniarchiveFilter, &QCheckBox::toggled, this, &CustomPage::filterChanged);
    connect(ui->refreshBtn, &QPushButton::clicked, this, &CustomPage::refresh);

    connect(ui->officialChangelogBtn, &QPushButton::clicked, this, &CustomPage::openOfficialChangelog);
    connect(ui->internalChangelogBtn, &QPushButton::clicked, this, &CustomPage::openInternalChangelog);

    connect(ui->loaderVersionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedLoaderVersion);

    auto bindLoader = [this](QRadioButton* btn) {
        connect(btn, &QRadioButton::toggled, this, [this](bool checked) {
            if (checked)
                loaderFilterChanged();
        });
    };
    bindLoader(ui->noneFilter);
    bindLoader(ui->neoForgeFilter);
    bindLoader(ui->forgeFilter);
    bindLoader(ui->fabricFilter);
    bindLoader(ui->quiltFilter);
    bindLoader(ui->liteLoaderFilter);
    bindLoader(ui->ornitheFilter);
    bindLoader(ui->legacyFabricFilter);
    bindLoader(ui->babricFilter);
    bindLoader(ui->babricBtaFilter);
    bindLoader(ui->cleanroomFilter);
    bindLoader(ui->nilLoaderFilter);
    bindLoader(ui->stationApiFilter);
    bindLoader(ui->modLoaderFilter);
    bindLoader(ui->riftFilter);

    connect(ui->loaderRefreshBtn, &QPushButton::clicked, this, &CustomPage::loaderRefresh);
}

void CustomPage::openedImpl()
{
    if (!initialized) {
        auto task = APPLICATION->metadataIndex()->loadTask(Net::Mode::Online);
        connect(task.get(), &Task::finished, this, [this]() {
            auto vlist = APPLICATION->metadataIndex()->get("net.minecraft");
            ui->versionList->initialize(vlist.get());
            ui->versionList->loadList(true);
        });
        task->start();
        initialized = true;
    } else {
        suggestCurrent();
    }
}

void CustomPage::refresh()
{
    auto task = APPLICATION->metadataIndex()->loadTask(Net::Mode::Online);
    connect(task.get(), &Task::finished, this, [this]() {
        ui->versionList->loadList(true);
        if (!ui->noneFilter->isChecked() && !m_selectedLoader.isEmpty()) {
            ui->loaderVersionList->loadList(true);
        }
    });
    task->start();
}

void CustomPage::loaderRefresh()
{
    if (ui->noneFilter->isChecked() || m_selectedLoader.isEmpty())
        return;
    auto task = APPLICATION->metadataIndex()->loadTask(Net::Mode::Online);
    connect(task.get(), &Task::finished, this, [this]() {
        ui->loaderVersionList->loadList(true);
    });
    task->start();
}

void CustomPage::filterChanged()
{
    QStringList out;
    if (ui->alphaFilter->isChecked())
        out << "(alpha|old_alpha)";
    if (ui->betaFilter->isChecked())
        out << "(beta|old_beta)";
    if (ui->snapshotFilter->isChecked())
        out << "(snapshot)";
    if (ui->releaseFilter->isChecked())
        out << "(release)";
    if (ui->experimentsFilter->isChecked())
        out << "(experiment)";
    if (ui->betacraftFilter->isChecked())
        out << "(betacraft|old_alpha|old_beta|release)";
    if (ui->omniarchiveFilter->isChecked())
        out << "(omniarchive|old_alpha|old_beta|release)";
    if (ui->aprilFoolsFilter->isChecked())
        out << "(april-fools)";

    const QString regexp = out.isEmpty() ? QStringLiteral("^$") : QString("^(%1)$").arg(out.join('|'));
    ui->versionList->setFilter(BaseVersionList::TypeRole, Filters::regexp(QRegularExpression(regexp)));

    const QString search = ui->versionSearchEdit->text().trimmed();
    const QString aprilFoolsPattern =
        "15w14a|1\\.RV-Pre1|3D Shareware v1\\.34|20w14infinite|20w14~|22w13oneblockatatime|23w13a_or_b|24w14potato|25w14craftmine";

    QString versionRegex;
    if (!ui->aprilFoolsFilter->isChecked() && !search.isEmpty()) {
        versionRegex = QString("^(?!(%1)$).*%2").arg(aprilFoolsPattern, QRegularExpression::escape(search));
    } else if (!ui->aprilFoolsFilter->isChecked()) {
        versionRegex = QString("^(?!(%1)$).*$").arg(aprilFoolsPattern);
    } else if (!search.isEmpty()) {
        versionRegex = QRegularExpression::escape(search);
    }

    ui->versionList->setFilter(BaseVersionList::VersionRole,
                               Filters::regexp(QRegularExpression(versionRegex, QRegularExpression::CaseInsensitiveOption)));
}

static QString normalizeWikiPageTitle(const QString& rawVer)
{
    QString clean = rawVer;
    clean.remove("-lwjgl3", Qt::CaseInsensitive);
    clean.remove(QRegularExpression("^omni[-_]", QRegularExpression::CaseInsensitiveOption));
    if (clean.startsWith("inf-"))
        return "Infdev_" + clean.mid(4);
    if (clean.startsWith("in-"))
        return "Indev_" + clean.mid(3);
    if (clean.startsWith("rd-"))
        return "Pre-Classic_" + clean;
    if (clean.startsWith("c0."))
        return "Classic_" + clean.mid(1);
    if (clean.startsWith('a') && clean.size() > 1 && clean[1].isDigit())
        return "Alpha_v" + clean.mid(1);
    if (clean.startsWith('b') && clean.size() > 1 && clean[1].isDigit())
        return "Beta_" + clean.mid(1);
    return clean;
}

void CustomPage::openOfficialChangelog()
{
    if (!m_selectedVersion)
        return;
    const QString ver = m_selectedVersion->descriptor();
    const QString type = m_selectedVersion->typeString();

    const bool isArchive = (type == "omniarchive" || type == "betacraft" || type == "old_alpha" || type == "old_beta" ||
                            ver.contains("omni", Qt::CaseInsensitive) || ver.contains("betacraft", Qt::CaseInsensitive) ||
                            ver.contains("-lwjgl3", Qt::CaseInsensitive) || ver.startsWith("inf-") || ver.startsWith("in-") ||
                            ver.startsWith("rd-") || ver.startsWith("c0.") || ver.startsWith("a1.") || ver.startsWith("b1."));
    if (isArchive) {
        DesktopServices::openUrl(QUrl(QStringLiteral("https://omniarchive.uk")));
        return;
    }

    QString slug = ver;
    slug.replace('.', '-');
    const QString hostMc = QStringLiteral("https://minecraft.net");
    const QString hostWiki = QStringLiteral("https://minecraft.wiki");
    if (type == "release") {
        DesktopServices::openUrl(QUrl(hostMc + "/en-us/article/minecraft-java-edition-" + slug));
    } else if (type == "snapshot") {
        DesktopServices::openUrl(QUrl(hostMc + "/en-us/article/minecraft-snapshot-" + slug.toLower()));
    } else {
        DesktopServices::openUrl(QUrl(hostWiki + "/w/Java_Edition_" + normalizeWikiPageTitle(ver)));
    }
}

void CustomPage::openInternalChangelog()
{
    if (!m_selectedVersion)
        return;

    const QString ver = m_selectedVersion->descriptor();
    const QString type = m_selectedVersion->typeString();
    const QString wikiTitle = normalizeWikiPageTitle(ver);
    const QString omniUrl = QStringLiteral("https://omniarchive.net");
    const QString wikiUrl = QStringLiteral("https://minecraft.wiki_") + wikiTitle;

    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Changelog — Minecraft %1").arg(ver));
    dlg->resize(680, 480);

    auto* layout = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser(dlg);
    browser->setOpenExternalLinks(true);
    browser->setHtml(QString::fromUtf8(R"(<h3>Minecraft %1</h3><p><b>Type:</b> %2 | <a href="%3">Open Omniarchive</a></p><p>Loading changelog from Minecraft Wiki...</p>)")
                         .arg(ver, type, omniUrl));
    layout->addWidget(browser);

    auto* nam = new QNetworkAccessManager(dlg);
    const QString hostWiki = QStringLiteral("https://minecraft.wiki");
    const QString encodedVer = QString::fromUtf8(QUrl::toPercentEncoding("Java_Edition_" + wikiTitle));
    const QUrl apiUrl(hostWiki + "/api.php?action=query&prop=extracts&exintro=1&titles=" + encodedVer + "&format=json");
    QNetworkRequest req(apiUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
    auto* reply = nam->get(req);

    connect(reply, &QNetworkReply::finished, dlg, [reply, browser, ver, type, wikiUrl, omniUrl]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            browser->setHtml(QString::fromUtf8(R"(<h3>Minecraft %1</h3><p>Failed to fetch changelog: %2</p><p><a href="%3">Open Wiki</a> | <a href="%4">Open Omniarchive</a></p>)")
                                 .arg(ver, reply->errorString(), wikiUrl, omniUrl));
            return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto pages = doc.object()["query"].toObject()["pages"].toObject();
        QString extract;
        for (auto it = pages.begin(); it != pages.end(); ++it) {
            extract = it.value().toObject()["extract"].toString();
            if (!extract.isEmpty())
                break;
        }
        if (extract.isEmpty()) {
            extract = QString::fromUtf8(R"(<p>No detailed summary found on Wiki. <a href="%1">Open Wiki Page</a> | <a href="%2">Open Omniarchive</a></p>)")
                          .arg(wikiUrl, omniUrl);
        }
        browser->setHtml(QString::fromUtf8(R"(<h2>Minecraft %1 (%2)</h2><p><a href="%3">Omniarchive</a> | <a href="%4">Minecraft Wiki</a></p>%5)")
                             .arg(ver, type, omniUrl, wikiUrl, extract));
    });

    dlg->show();
}

void CustomPage::loaderFilterChanged()
{
    m_selectedLoaderVersion = nullptr;

        QString minecraftVersion;
    if (m_selectedVersion) {
        minecraftVersion = m_selectedVersion->descriptor();
    } else {
        m_selectedLoader.clear();
        ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
        ui->loaderVersionList->setEmptyString(tr("No Minecraft version is selected."));
        ui->loaderVersionList->setEmptyMode(VersionListView::String);
        suggestCurrent();
        return;
    }

    if (ui->noneFilter->isChecked()) {
        m_selectedLoader.clear();
        ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
        ui->loaderVersionList->setEmptyString(tr("No mod loader is selected."));
        ui->loaderVersionList->setEmptyMode(VersionListView::String);
        suggestCurrent();
        return;
    } else if (ui->neoForgeFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "net.neoforged";
} else if (ui->forgeFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "net.minecraftforge";
} else if (ui->fabricFilter->isChecked()) {
if (Version(minecraftVersion) >= Version("1.14"))
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
else
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
m_selectedLoader = "net.fabricmc.fabric-loader";
} else if (ui->quiltFilter->isChecked()) {
if (Version(minecraftVersion) >= Version("1.14"))
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
else
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
m_selectedLoader = "org.quiltmc.quilt-loader";
} else if (ui->liteLoaderFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "com.mumfrey.liteloader";
} else if (ui->ornitheFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
m_selectedLoader = "net.ornithemc.osl";
} else if (ui->legacyFabricFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
m_selectedLoader = "net.legacyfabric.fabric-loader";
} else if (ui->babricFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "babric.fabric-loader";
} else if (ui->babricBtaFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
m_selectedLoader = "babric.bta";
} else if (ui->cleanroomFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "com.cleanroommc.cleanroom";
} else if (ui->nilLoaderFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "");
m_selectedLoader = "com.unascribed.nilloader";
} else if (ui->stationApiFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "net.modificationstation.stationapi";
} else if (ui->modLoaderFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "com.risugami.modloader";
} else if (ui->riftFilter->isChecked()) {
ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, minecraftVersion);
m_selectedLoader = "org.dimdev.rift";
}
auto vlist = APPLICATION->metadataIndex()->get(m_selectedLoader);
ui->loaderVersionList->initialize(vlist.get());
ui->loaderVersionList->selectRecommended();
ui->loaderVersionList->setEmptyString(tr("No versions are currently available for Minecraft %1").arg(minecraftVersion));
suggestCurrent();
}
CustomPage::~CustomPage()
{
delete ui;
}
bool CustomPage::shouldDisplay() const
{
return true;
}
void CustomPage::retranslate()
{
ui->retranslateUi(this);
}
BaseVersion::Ptr CustomPage::selectedVersion() const
{
return m_selectedVersion;
}
BaseVersion::Ptr CustomPage::selectedLoaderVersion() const
{
return m_selectedLoaderVersion;
}
QString CustomPage::selectedLoader() const
{
return m_selectedLoader;
}
void CustomPage::suggestCurrent()
{
if (!isOpened) {
return;
}
if (!m_selectedVersion) {
dialog->setSuggestedPack();
return;
}
if (ui->loaderVersionList->selectedVersion() == nullptr || m_selectedLoader.isEmpty())
dialog->setSuggestedPack(m_selectedVersion->descriptor(), new VanillaCreationTask(m_selectedVersion));
else {
dialog->setSuggestedPack(m_selectedVersion->descriptor(),
new VanillaCreationTask(m_selectedVersion, m_selectedLoader, m_selectedLoaderVersion));
}
dialog->setSuggestedIcon("default");
}
void CustomPage::setSelectedVersion(BaseVersion::Ptr version)
{
m_selectedVersion = version;
const bool hasVer = (version != nullptr);
ui->officialChangelogBtn->setEnabled(hasVer);
ui->internalChangelogBtn->setEnabled(hasVer);
suggestCurrent();
loaderFilterChanged();
}
void CustomPage::setSelectedLoaderVersion(BaseVersion::Ptr version)
{
m_selectedLoaderVersion = version;
suggestCurrent();
}

