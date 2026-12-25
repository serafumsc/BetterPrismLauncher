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
#include "ui/dialogs/NewInstanceDialog.h"

CustomPage::CustomPage(NewInstanceDialog* dialog, QWidget* parent) : QWidget(parent), dialog(dialog), ui(new Ui::CustomPage)
{
    ui->setupUi(this);
    connect(ui->versionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedVersion);
    filterChanged();

    connect(ui->versionSearchEdit, &QLineEdit::textChanged, this, &CustomPage::filterChanged);
    connect(ui->alphaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->betaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->snapshotFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->aprilFoolsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->releaseFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->experimentsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->betacraftFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->omniarchiveFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->refreshBtn, &QPushButton::clicked, this, &CustomPage::refresh);

    connect(ui->officialChangelogBtn, &QPushButton::clicked, this, &CustomPage::openOfficialChangelog);
    connect(ui->internalChangelogBtn, &QPushButton::clicked, this, &CustomPage::openInternalChangelog);

    connect(ui->loaderVersionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedLoaderVersion);
    connect(ui->noneFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->neoForgeFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->forgeFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->fabricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->quiltFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->liteLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->ornitheFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->legacyFabricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->babricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->babricBtaFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->cleanroomFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->nilLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->stationApiFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->modLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->riftFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->loaderRefreshBtn, &QPushButton::clicked, this, &CustomPage::loaderRefresh);
}

void CustomPage::openedImpl()
{
    if (!initialized) {
        auto vlist = APPLICATION->metadataIndex()->get("net.minecraft");
        ui->versionList->initialize(vlist.get());
        initialized = true;
    } else {
        suggestCurrent();
    }
}

void CustomPage::refresh()
{
    ui->versionList->loadList(true);
}

void CustomPage::loaderRefresh()
{
    if (ui->noneFilter->isChecked())
        return;
    ui->loaderVersionList->loadList(true);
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
        out << "(betacraft|old_alpha|old_beta|alpha|beta)";
    if (ui->omniarchiveFilter->isChecked())
        out << "(omniarchive|old_alpha|old_beta|alpha|beta)";
    if (ui->aprilFoolsFilter->isChecked())
        out << "(april-fools)";

    auto regexp = out.join('|');
    ui->versionList->setFilter(BaseVersionList::TypeRole, Filters::regexp(QRegularExpression(regexp)));

    const QString search = ui->versionSearchEdit->text().trimmed();
    const QString aprilFoolsPattern =
        "^(15w14a|1\\.RV-Pre1|3D Shareware v1\\.34|20w14infinite|20w14~|22w13oneblockatatime|23w13a_or_b|24w14potato|25w14craftmine)$";

    QString versionRegex;
    if (!ui->aprilFoolsFilter->isChecked() && !search.isEmpty()) {
        versionRegex = QString("^(?!%1).*").arg(aprilFoolsPattern.mid(1, aprilFoolsPattern.length() - 2)) +
                       QRegularExpression::escape(search);
    } else if (!ui->aprilFoolsFilter->isChecked()) {
        versionRegex = QString("^(?!%1).*$").arg(aprilFoolsPattern.mid(1, aprilFoolsPattern.length() - 2));
    } else if (!search.isEmpty()) {
        versionRegex = QRegularExpression::escape(search);
    }

    ui->versionList->setFilter(BaseVersionList::VersionRole,
                               Filters::regexp(QRegularExpression(versionRegex, QRegularExpression::CaseInsensitiveOption)));
}

void CustomPage::openOfficialChangelog()
{
    if (!m_selectedVersion)
        return;
    const QString ver = m_selectedVersion->descriptor();
    QString slug = ver;
    slug.replace('.', '-');
    const QString hostMc = QStringLiteral("https://minecraft.net");
    const QString hostWiki = QStringLiteral("https://minecraft.wiki");
    if (m_selectedVersion->typeString() == "release") {
        DesktopServices::openUrl(QUrl(hostMc + "/en-us/article/minecraft-java-edition-" + slug));
    } else if (m_selectedVersion->typeString() == "snapshot") {
        DesktopServices::openUrl(QUrl(hostMc + "/en-us/article/minecraft-snapshot-" + slug.toLower()));
    } else {
        DesktopServices::openUrl(QUrl(hostWiki + "/w/Java_Edition_" + ver));
    }
}

void CustomPage::openInternalChangelog()
{
    if (!m_selectedVersion)
        return;

    const QString ver = m_selectedVersion->descriptor();
    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Changelog — Minecraft %1").arg(ver));
    dlg->resize(680, 480);

    auto* layout = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser(dlg);
    browser->setOpenExternalLinks(true);
    browser->setHtml(tr("<h3>Minecraft %1</h3><p><b>Type:</b> %2</p><p>Loading changelog from Minecraft Wiki...</p>")
                         .arg(ver, m_selectedVersion->typeString()));
    layout->addWidget(browser);

    auto* nam = new QNetworkAccessManager(dlg);
    const QString hostWiki = QStringLiteral("https://minecraft.wiki");
    const QString encodedVer = QString::fromUtf8(QUrl::toPercentEncoding("Java_Edition_" + ver));
    const QUrl apiUrl(hostWiki + "/api.php?action=query&prop=extracts&exintro=1&titles=" + encodedVer + "&format=json");
    QNetworkRequest req(apiUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "PineconeMC/12.0");
    auto* reply = nam->get(req);

    connect(reply, &QNetworkReply::finished, dlg, [reply, browser, ver, type = m_selectedVersion->typeString()]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            browser->setHtml(tr("<h3>Minecraft %1</h3><p><b>Type:</b> %2</p><p>Failed to fetch changelog: %3</p>")
                                 .arg(ver, type, reply->errorString()));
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
            extract = tr("<p>No detailed summary found. Use the Official Changelog button to open the full web page.</p>");
        }
        browser->setHtml(QString("<h2>Minecraft %1 (%2)</h2>%3").arg(ver, type, extract));
    });

    dlg->show();
}

void CustomPage::loaderFilterChanged()
{
    QString minecraftVersion;
    if (m_selectedVersion) {
        minecraftVersion = m_selectedVersion->descriptor();
    } else {
        ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
        ui->loaderVersionList->setEmptyString(tr("No Minecraft version is selected."));
        ui->loaderVersionList->setEmptyMode(VersionListView::String);
        return;
    }
    if (ui->noneFilter->isChecked()) {
        ui->loaderVersionList->setExactFilter(BaseVersionList::ParentVersionRole, "AAA");
        ui->loaderVersionList->setEmptyString(tr("No mod loader is selected."));
        ui->loaderVersionList->setEmptyMode(VersionListView::String);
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
        m_selectedLoader = "babric.loader";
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
if (ui->loaderVersionList->selectedVersion() == nullptr)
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

