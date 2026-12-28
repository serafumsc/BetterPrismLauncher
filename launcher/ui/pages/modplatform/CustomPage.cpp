// SPDX-License-Identifier: GPL-3.0-only
#include "CustomPage.h"
#include "ui_CustomPage.h"

#include <QCoreApplication>
#include <QDialog>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBrowser>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "Filter.h"
#include "VersionProxyModel.h"
#include "meta/Index.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "ui/dialogs/NewInstanceDialog.h"

namespace {
QHash<QString, QString>& dynamicUpdateTitles()
{
    static QHash<QString, QString> map;
    return map;
}

void ensureUpdateTitlesLoaded()
{
    static bool requested = false;
    if (requested)
        return;
    requested = true;

    auto* nam = new QNetworkAccessManager(qApp);
    const QString rawHost = QStringLiteral("https://raw.") + QStringLiteral("githubusercontent.com");
    const QUrl url(rawHost + QStringLiteral("/serafumsc/meta/main/net.minecraft/updates.json"));
    auto* reply = nam->get(QNetworkRequest(url));
    QObject::connect(reply, &QNetworkReply::finished, [reply, nam]() {
        reply->deleteLater();
        nam->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return;
        const auto obj = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("updates")).toObject();
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            dynamicUpdateTitles().insert(it.key(), it.value().toString().toLower());
        }
    });
}

QString resolveUpdateAliasRegex(const QString& rawSearch)
{
    ensureUpdateTitlesLoaded();
    const QString s = rawSearch.trimmed().toLower();
    if (s.isEmpty())
        return {};

    QStringList matchedVersions;
    const auto& dyn = dynamicUpdateTitles();
    for (auto it = dyn.constBegin(); it != dyn.constEnd(); ++it) {
        if (it.value().contains(s)) {
            matchedVersions << QRegularExpression::escape(it.key());
        }
    }

    struct AliasEntry {
        const char* keyword;
        const char* versionRegex;
    };

    static const AliasEntry aliases[] = {
        {"halloween", "a1[.]2[.]0.*"},
        {"seecret", "a1[.]0[.](4|5|11|14|15|16|17).*"},
        {"adventure", "(b1[.]8.*|1[.]0[.]0)"},
        {"pretty scary", "1[.]4[.]2"},
        {"redstone", "1[.]5([.][12])?"},
        {"horse", "1[.]6[.][124]"},
        {"changed the world", "1[.]7[.][2-9]|1[.]7[.]10"},
        {"bountiful", "1[.]8([.][1-9])?"},
        {"combat", "1[.]9([.][1-4])?"},
        {"frostburn", "1[.]10([.][12])?"},
        {"exploration", "1[.]11([.][12])?"},
        {"world of color", "1[.]12([.][12])?"},
        {"aquatic", "1[.]13([.][12])?"},
        {"village", "1[.]14([.][1-4])?"},
        {"pillage", "1[.]14([.][1-4])?"},
        {"buzzy", "1[.]15([.][12])?"},
        {"bees", "1[.]15([.][12])?"},
        {"nether", "1[.]16([.][1-5])?"},
        {"caves", "1[.]1[78]([.][12])?"},
        {"cliffs", "1[.]1[78]([.][12])?"},
        {"wild", "1[.]19([.][1-4])?"},
        {"trails", "1[.]20([.][1-4])?"},
        {"tales", "1[.]20([.][1-4])?"},
        {"bats and pots", "1[.]20[.][34]"},
        {"armored paws", "1[.]20[.][56]"},
        {"tricky", "1[.]21([.]1)?"},
        {"trials", "1[.]21([.]1)?"},
        {"bundles", "1[.]21[.][23]"},
        {"garden awakens", "1[.]21[.]4"},
        {"spring to life", "1[.]21[.]5"},
        {"chase the skies", "1[.]21[.][678]"},
        {"copper age", "1[.]21[.](9|10)"},
        {"mounts of mayhem", "1[.]21[.]11"},
        {"tiny takeover", "26[.]1([.][12])?"},
        {"chaos cubed", "26[.]2"},
        {"wilderness bound", "26[.]3"},
        {"deep freeze", "26[.]4([.]1)?"},
    };

    for (const auto& item : aliases) {
        if (s.contains(QLatin1String(item.keyword))) {
            matchedVersions << QLatin1String(item.versionRegex);
        }
    }

        if (!matchedVersions.isEmpty()) {
        matchedVersions << QRegularExpression::escape(rawSearch.trimmed());
        return QString("(?:%1)").arg(matchedVersions.join('|'));
    }
    return QRegularExpression::escape(rawSearch.trimmed());
}

QString normalizeWikiPageTitle(const QString& rawVer)
{
    QString clean = rawVer.trimmed();
    clean.remove("-lwjgl3", Qt::CaseInsensitive);
    clean.remove(QRegularExpression("^omni[-_]", QRegularExpression::CaseInsensitiveOption));
    clean.remove(QRegularExpression("^betacraft[-_]", QRegularExpression::CaseInsensitiveOption));

    if (clean.startsWith("inf-"))
        return "Java_Edition_Infdev_" + clean.mid(4);
    if (clean.startsWith("in-"))
        return "Java_Edition_Indev_" + clean.mid(3);
    if (clean.startsWith("rd-"))
        return "Java_Edition_pre-Classic_" + clean;
    if (clean.startsWith("c0."))
        return "Java_Edition_Classic_" + clean.mid(1);
    if (clean.startsWith('a') && clean.size() > 1 && clean[1].isDigit())
        return "Java_Edition_Alpha_v" + clean.mid(1);
    if (clean.startsWith('b') && clean.size() > 1 && clean[1].isDigit())
        return "Java_Edition_Beta_" + clean.mid(1);
    return "Java_Edition_" + clean;
}

QString makeLink(const QString& url, const QString& label)
{
    const QString lt = QString(QChar(60));
    const QString gt = QString(QChar(62));
    return lt + "a href=\"" + url + "\"" + gt + label + lt + "/a" + gt;
}

}  // namespace

CustomPage::CustomPage(NewInstanceDialog* dialog, QWidget* parent) : QWidget(parent), dialog(dialog), ui(new Ui::CustomPage)
{
    ui->setupUi(this);
    ensureUpdateTitlesLoaded();
    

    connect(ui->refreshBtn, &QPushButton::clicked, this, &CustomPage::refresh);
    connect(ui->loaderRefreshBtn, &QPushButton::clicked, this, &CustomPage::loaderRefresh);
    connect(ui->officialChangelogBtn, &QPushButton::clicked, this, &CustomPage::openOfficialChangelog);
    connect(ui->internalChangelogBtn, &QPushButton::clicked, this, &CustomPage::openInternalChangelog);

    connect(ui->alphaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->betaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->snapshotFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->preReleaseFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->releaseFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->experimentsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->betacraftFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->omniarchiveFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
        for (QCheckBox* cb : {
        ui->combatTestsFilter, ui->specialDevFilter, ui->unobfuscatedFilter,
        ui->demoFilter, ui->lwjgl3Filter, ui->infdevFilter, ui->indevFilter,
        ui->survivalTestFilter, ui->multiplayerTestFilter, ui->classicFilter,
        ui->preClassicFilter, ui->pcFilter
    }) {
        connect(cb, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    }
    connect(ui->aprilFoolsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
    connect(ui->versionSearchEdit, &QLineEdit::textChanged, this, &CustomPage::filterChanged);

    connect(ui->noneFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->neoForgeFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->forgeFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->fabricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->quiltFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->liteLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->ornitheFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->legacyFabricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->babricFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->cleanroomFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->nilLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->babricBtaFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->stationApiFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->modLoaderFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);
    connect(ui->riftFilter, &QRadioButton::toggled, this, &CustomPage::loaderFilterChanged);

    connect(ui->versionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedVersion);
    connect(ui->loaderVersionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedLoaderVersion);

    ui->versionList->initialize(APPLICATION->metadataIndex()->get("net.minecraft").get());
        if (auto* header = ui->versionList->view()->header()) {
        header->setSectionResizeMode(0, QHeaderView::Stretch);
    }
    filterChanged();
    loaderFilterChanged();
}

CustomPage::~CustomPage()
{
    delete ui;
}

bool CustomPage::shouldDisplay() const
{
    return true;
}

void CustomPage::openedImpl()
{
    if (!initialized) {
        ui->versionList->loadList();
        initialized = true;
    }
}

void CustomPage::retranslate()
{
    ui->retranslateUi(this);
}

void CustomPage::suggestCurrent()
{
    if (!m_selectedVersion) {
        dialog->setSuggestedPack();
        return;
    }

    const QString verName = m_selectedVersion->descriptor();
    if (!m_selectedLoader.isEmpty() && m_selectedLoaderVersion) {
        dialog->setSuggestedPack(verName, new VanillaCreationTask(m_selectedVersion, m_selectedLoader, m_selectedLoaderVersion));
    } else {
        dialog->setSuggestedPack(verName, new VanillaCreationTask(m_selectedVersion));
    }
}
void CustomPage::setSelectedVersion(BaseVersion::Ptr version)
{
    m_selectedVersion = version;
    const bool strictMcFilter = (m_selectedLoader == "net.minecraftforge" || m_selectedLoader == "net.neoforged" ||
                                 m_selectedLoader == "net.modificationstation.stationapi" || m_selectedLoader == "com.risugami.modloader" ||
                                 m_selectedLoader == "org.dimdev.rift");
    if (m_selectedVersion && strictMcFilter) {
        ui->loaderVersionList->setFilter(BaseVersionList::ParentVersionRole, Filters::equals(m_selectedVersion->descriptor()));
    } else {
        ui->loaderVersionList->setFilter(BaseVersionList::ParentVersionRole, Filters::regexp(QRegularExpression(".*")));
    }
    suggestCurrent();
    updateChangelogButtons();
}

void CustomPage::setSelectedLoaderVersion(BaseVersion::Ptr version)
{
    m_selectedLoaderVersion = version;
    suggestCurrent();
}

void CustomPage::loaderFilterChanged()
{
    if (ui->neoForgeFilter->isChecked())
        m_selectedLoader = "net.neoforged";
    else if (ui->forgeFilter->isChecked())
        m_selectedLoader = "net.minecraftforge";
    else if (ui->fabricFilter->isChecked())
        m_selectedLoader = "net.fabricmc.fabric-loader";
    else if (ui->quiltFilter->isChecked())
        m_selectedLoader = "org.quiltmc.quilt-loader";
    else if (ui->liteLoaderFilter->isChecked())
        m_selectedLoader = "com.mumfrey.liteloader";
    else if (ui->ornitheFilter->isChecked())
        m_selectedLoader = "net.ornithemc.osl";
    else if (ui->legacyFabricFilter->isChecked())
        m_selectedLoader = "net.legacyfabric.fabric-loader";
    else if (ui->babricFilter->isChecked())
        m_selectedLoader = "babric.fabric-loader";
    else if (ui->cleanroomFilter->isChecked())
        m_selectedLoader = "com.cleanroommc.cleanroom";
    else if (ui->nilLoaderFilter->isChecked())
        m_selectedLoader = "com.unascribed.nilloader";
    else if (ui->babricBtaFilter->isChecked())
        m_selectedLoader = "babric.bta";
    else if (ui->stationApiFilter->isChecked())
        m_selectedLoader = "net.modificationstation.stationapi";
    else if (ui->modLoaderFilter->isChecked())
        m_selectedLoader = "com.risugami.modloader";
    else if (ui->riftFilter->isChecked())
        m_selectedLoader = "org.dimdev.rift";
    else
        m_selectedLoader.clear();

    if (m_selectedLoader.isEmpty()) {
        m_selectedLoaderVersion.reset();
        ui->loaderVersionList->setEnabled(false);
        suggestCurrent();
        return;
    }

    ui->loaderVersionList->setEnabled(true);
    auto list = APPLICATION->metadataIndex()->get(m_selectedLoader);
    if (list) {
        ui->loaderVersionList->initialize(list.get());
        const bool strictMcFilter = (m_selectedLoader == "net.minecraftforge" || m_selectedLoader == "net.neoforged" ||
                                     m_selectedLoader == "net.modificationstation.stationapi" ||
                                     m_selectedLoader == "com.risugami.modloader" || m_selectedLoader == "org.dimdev.rift");
        if (m_selectedVersion && strictMcFilter) {
            ui->loaderVersionList->setFilter(BaseVersionList::ParentVersionRole, Filters::equals(m_selectedVersion->descriptor()));
        } else {
            ui->loaderVersionList->setFilter(BaseVersionList::ParentVersionRole, Filters::regexp(QRegularExpression(".*")));
        }
        ui->loaderVersionList->loadList();
    }
    suggestCurrent();
}

void CustomPage::updateChangelogButtons()
{
    const bool hasVer = static_cast<bool>(m_selectedVersion);
    ui->officialChangelogBtn->setEnabled(hasVer);
    ui->internalChangelogBtn->setEnabled(hasVer);
}

void CustomPage::refresh()
{
    ui->versionList->loadList(true);
    if (!m_selectedLoader.isEmpty()) {
        loaderRefresh();
    }
}

void CustomPage::loaderRefresh()
{
    if (!m_selectedLoader.isEmpty()) {
        ui->loaderVersionList->loadList(true);
    }
}

void CustomPage::filterChanged()
{
    const bool relOn = ui->releaseFilter->isChecked();
    const bool preOn = ui->preReleaseFilter->isChecked();
    const bool snapOn = ui->snapshotFilter->isChecked();
    const bool aprilOn = ui->aprilFoolsFilter->isChecked();
    const bool expOn = ui->experimentsFilter->isChecked();
    const bool combatOn = ui->combatTestsFilter->isChecked();
    const bool specialOn = ui->specialDevFilter->isChecked();
    const bool unobfOn = ui->unobfuscatedFilter->isChecked();
    const bool demoOn = ui->demoFilter->isChecked();
    const bool lwjgl3On = ui->lwjgl3Filter->isChecked();
    const bool bcOn = ui->betacraftFilter->isChecked();

    const bool betaOn = ui->betaFilter->isChecked();
    const bool alphaOn = ui->alphaFilter->isChecked();
    const bool infdevOn = ui->infdevFilter->isChecked();
    const bool indevOn = ui->indevFilter->isChecked();
    const bool survTestOn = ui->survivalTestFilter->isChecked();
    const bool mpTestOn = ui->multiplayerTestFilter->isChecked();
    const bool classicOn = ui->classicFilter->isChecked();
    const bool preClassicOn = ui->preClassicFilter->isChecked();
    const bool pcOn = ui->pcFilter->isChecked();
    const bool omniOn = ui->omniarchiveFilter->isChecked();

    QStringList types;
    if (relOn)
        types << "release";
    if (preOn)
        types << "pre-release" << "release_candidate" << "snapshot";
    if (snapOn || aprilOn)
        types << "snapshot" << "april-fools";
    if (expOn)
        types << "experiment" << "snapshot" << "special";
    if (combatOn)
        types << "combat-test" << "experiment" << "snapshot";
    if (specialOn)
        types << "special" << "experiment" << "snapshot" << "release";
    if (unobfOn)
        types << "unobfuscated" << "release" << "snapshot";
    if (demoOn)
        types << "demo" << "release" << "old_alpha" << "old_beta";
    if (lwjgl3On)
        types << "lwjgl3" << "release" << "snapshot";
    if (betaOn)
        types << "beta" << "old_beta";
    if (alphaOn)
        types << "alpha" << "old_alpha";
    if (infdevOn)
        types << "infdev" << "old_alpha";
    if (indevOn)
        types << "indev" << "old_alpha";
    if (survTestOn)
        types << "survival-test" << "old_alpha" << "classic";
    if (mpTestOn)
        types << "multiplayer-test" << "old_alpha" << "classic";
    if (classicOn)
        types << "classic" << "old_alpha";
    if (preClassicOn)
        types << "pre-classic" << "old_alpha";
    if (pcOn)
        types << "pc" << "old_alpha" << "old_beta" << "release";
    if (bcOn)
        types << "betacraft";
    if (omniOn)
        types << "omniarchive";

    types.removeDuplicates();
    const QString typeRegexp = types.isEmpty() ? QStringLiteral("^$") : QString("^(%1)$").arg(types.join('|'));
    ui->versionList->setFilter(BaseVersionList::TypeRole, Filters::regexp(QRegularExpression(typeRegexp)));

    const QString search = ui->versionSearchEdit->text().trimmed();
    const QString searchPattern = resolveUpdateAliasRegex(search);
    const QString aprilPattern =
        "15w14a|1[.]RV-Pre1|3D Shareware v1[.]34|20w14infinite|20w14~|22w13oneblockatatime|23w13a_or_b|24w14potato|25w14craftmine";

    QStringList excludeParts;
    if (!aprilOn)
        excludeParts << aprilPattern;
    if (!preOn)
        excludeParts << ".*-(pre|rc)[0-9]*.*";
    if (!lwjgl3On)
        excludeParts << ".*-lwjgl3.*";
    if (!combatOn)
        excludeParts << ".*combat.*";
    if (!specialOn)
        excludeParts << ".*(special|dev|test).*";
    if (!unobfOn)
        excludeParts << ".*unobfuscated.*";
    if (!demoOn)
        excludeParts << ".*(demo|pc-gamer).*";
    if (!alphaOn && !bcOn && !omniOn)
        excludeParts << "(a1[.]|alpha-).*";
    if (!infdevOn && !bcOn && !omniOn)
        excludeParts << "(inf-|infdev-).*";
    if (!indevOn && !bcOn && !omniOn)
        excludeParts << "(in-|indev-).*";
    if (!survTestOn && !bcOn && !omniOn)
        excludeParts << ".*(_st|survival-test).*";
    if (!mpTestOn && !bcOn && !omniOn)
        excludeParts << ".*(multiplayer-test|c0\\.0\\.(1[5-9]|2[0-3])).*";
    if (!classicOn && !survTestOn && !mpTestOn && !bcOn && !omniOn)
        excludeParts << "(c0[.]|classic-).*";
    if (!preClassicOn && !bcOn && !omniOn)
        excludeParts << "(rd-|pre-classic-).*";
    if (!pcOn && !bcOn && !omniOn)
        excludeParts << "(pc-|.*-pc|pc-gamer).*";

    QStringList onlyInclude;
    if (!relOn && !snapOn && !expOn) {
        if (aprilOn) onlyInclude << aprilPattern;
        if (preOn) onlyInclude << ".*-(pre|rc)[0-9]*.*";
        if (combatOn) onlyInclude << ".*combat.*";
        if (specialOn) onlyInclude << ".*(special|dev|test).*";
        if (unobfOn) onlyInclude << ".*unobfuscated.*";
        if (demoOn) onlyInclude << ".*(demo|pc-gamer).*";
        if (lwjgl3On) onlyInclude << ".*-lwjgl3.*";
        if (indevOn) onlyInclude << "(in-|indev-).*";
        if (infdevOn) onlyInclude << "(inf-|infdev-).*";
        if (survTestOn) onlyInclude << ".*(_st|survival-test).*";
        if (mpTestOn) onlyInclude << ".*(multiplayer-test|c0\\.0\\.(1[5-9]|2[0-3])).*";
        if (classicOn) onlyInclude << "(c0[.]|classic-).*";
        if (preClassicOn) onlyInclude << "(rd-|pre-classic-).*";
        if (pcOn) onlyInclude << "(pc-|.*-pc|pc-gamer).*";
    }

    QString versionRegex;
    if (!onlyInclude.isEmpty()) {
        versionRegex = searchPattern.isEmpty()
            ? QString("^(%1)$").arg(onlyInclude.join('|'))
            : QString("^(%1)$.*%2").arg(onlyInclude.join('|'), searchPattern);
    } else if (!excludeParts.isEmpty() && !searchPattern.isEmpty()) {
        versionRegex = QString("^(?!(%1)$).*%2").arg(excludeParts.join('|'), searchPattern);
    } else if (!excludeParts.isEmpty()) {
        versionRegex = QString("^(?!(%1)$).*$").arg(excludeParts.join('|'));
    } else if (!searchPattern.isEmpty()) {
        versionRegex = searchPattern;
    }

    ui->versionList->setFilter(BaseVersionList::VersionRole,
                               Filters::regexp(QRegularExpression(versionRegex, QRegularExpression::CaseInsensitiveOption)));
}

void CustomPage::openOfficialChangelog()
{
    if (!m_selectedVersion)
        return;
    const QString ver = m_selectedVersion->descriptor();
    const QString type = m_selectedVersion->typeString();
    const QString wikiPage = normalizeWikiPageTitle(ver);
    const QString hostWiki = QStringLiteral("https://") + QStringLiteral("minecraft.wiki");
    const QString omniCatalog = QStringLiteral("https://") + QStringLiteral("omniarchive.net/downloads.html");

    const bool isArchive = (type == "omniarchive" || type == "betacraft" || type == "old_alpha" || type == "old_beta" ||
                            ver.contains("omni", Qt::CaseInsensitive) || ver.contains("betacraft", Qt::CaseInsensitive) ||
                            ver.contains("-lwjgl3", Qt::CaseInsensitive) || ver.startsWith("inf-") || ver.startsWith("in-") ||
                            ver.startsWith("rd-") || ver.startsWith("c0.") || ver.startsWith("a1.") || ver.startsWith("b1."));
    if (isArchive) {
        DesktopServices::openUrl(QUrl(omniCatalog));
        return;
    }

    DesktopServices::openUrl(QUrl(hostWiki + "/w/" + wikiPage));
}

void CustomPage::openInternalChangelog()
{
    if (!m_selectedVersion)
        return;

    const QString ver = m_selectedVersion->descriptor();
    const QString type = m_selectedVersion->typeString();
    const QString wikiPage = normalizeWikiPageTitle(ver);
    const QString omniUrl = QStringLiteral("https://") + QStringLiteral("omniarchive.net/");
    const QString hostWiki = QStringLiteral("https://") + QStringLiteral("minecraft.wiki");
    const QString hostNotes = QStringLiteral("https://launchercontent.") + QStringLiteral("mojang.com");
    const QString wikiUrl = hostWiki + "/w/" + wikiPage;

    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Ченджлог — Minecraft %1").arg(ver));
    dlg->resize(820, 620);

    auto* layout = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser(dlg);
    browser->setOpenExternalLinks(true);
    browser->setHtml(QString("Minecraft %1 (%2) — ").arg(ver, type) + makeLink(wikiUrl, "Minecraft Wiki") + " | " +
                     makeLink(omniUrl, "Omniarchive") + " — Загрузка списка изменений...");
    layout->addWidget(browser);

    auto* nam = new QNetworkAccessManager(dlg);

    auto renderCleanHtml = [browser, ver, type, omniUrl, hostWiki](const QString& sourceLabel, const QString& sourceLink, QString htmlText) {
        const QString lt = QString(QChar(60));
        const QString gt = QString(QChar(62));
        htmlText.remove(QRegularExpression(lt + R"(div[^>]*class="[^"]*(?:notaninfobox|portable-infobox|navbox|toc|hatnote|msgbox)[^"]*"[^>]*)" + gt + ".*?" + lt + "/div" + gt,
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.remove(QRegularExpression(lt + "aside[^>]*" + gt + ".*?" + lt + "/aside" + gt,
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.remove(QRegularExpression(lt + R"(table[^>]*class="[^"]*(?:infobox|navbox|wikitable)[^"]*"[^>]*)" + gt + ".*?" + lt + "/table" + gt,
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.remove(QRegularExpression(R"(\{\s*"title"\s*:.*?"footer"\s*:.*?\})",
                                           QRegularExpression::DotMatchesEverythingOption));
               htmlText.replace(QStringLiteral("src=\"/"), QString("src=\"%1/").arg(hostWiki));
        htmlText.replace(QStringLiteral("src=\"//"), QStringLiteral("src=\"https://"));
        htmlText.remove(QRegularExpression(lt + R"(span[^>]*class="[^"]*mw-editsection[^"]*"[^>]*)" + gt + ".*?" + lt + "/span" + gt,
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.replace(QStringLiteral("href=\"/w/"), QString("href=\"%1/w/").arg(hostWiki));
        htmlText.replace(QStringLiteral("href=\"/wiki/"), QString("href=\"%1/wiki/").arg(hostWiki));
            htmlText.remove(QRegularExpression(lt + "figure[^" + gt + "]*" + gt + ".*?" + lt + "/figure" + gt, QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
    htmlText.remove(QRegularExpression(lt + "img[^" + gt + "]*" + gt, QRegularExpression::CaseInsensitiveOption));

        const QString header = lt + "h2" + gt + "Minecraft " + ver + " (" + type + ")" + lt + "/h2" + gt +
                               lt + "p" + gt + makeLink(sourceLink, sourceLabel) + " | " + makeLink(omniUrl, "Каталог Omniarchive") + lt + "/p" + gt +
                               lt + "hr/" + gt;
        browser->setHtml(header + htmlText);
    };

                            auto loadFromWiki = [dlg, nam, browser, ver, type, wikiUrl, omniUrl, hostWiki, wikiPage, renderCleanHtml]() {
        QUrl apiUrl(hostWiki + "/api.php");
        QUrlQuery q;
        q.addQueryItem("action", "parse");
        q.addQueryItem("page", wikiPage);
        q.addQueryItem("prop", "text");
        q.addQueryItem("disableeditsection", "1");
        q.addQueryItem("redirects", "1");
        q.addQueryItem("format", "json");
        apiUrl.setQuery(q);

        QNetworkRequest req(apiUrl);
        req.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
        auto* reply = nam->get(req);

                       QObject::connect(reply, &QNetworkReply::finished, dlg, [reply, browser, ver, type, wikiUrl, omniUrl, hostWiki, wikiPage, renderCleanHtml]() {
            reply->deleteLater();
if (reply->error() != QNetworkReply::NoError) {
browser->setHtml(QString("Minecraft %1: ошибка сети (%2) — ").arg(ver, reply->errorString().toHtmlEscaped()) +
makeLink(wikiUrl, "Minecraft Wiki") + " | " + makeLink(omniUrl, "Omniarchive"));
return;
}
const auto doc = QJsonDocument::fromJson(reply->readAll());
const auto obj = doc.object();
const QString htmlText = obj["parse"].toObject()["text"].toObject()["*"].toString();
const QString resolvedTitle = obj["parse"].toObject()["title"].toString().replace(' ', '_');
if (!htmlText.isEmpty()) {
const QString finalTitle = resolvedTitle.isEmpty() ? wikiPage : resolvedTitle;
renderCleanHtml(QString("Открыть статью (%1) на Minecraft Wiki").arg(finalTitle), hostWiki + "/w/" + finalTitle, htmlText);
return;
}
browser->setHtml(QString("Minecraft %1 (%2): отдельная страница изменений не найдена — ").arg(ver, type) +
makeLink(wikiUrl, "Minecraft Wiki") + " | " + makeLink(omniUrl, "Omniarchive"));
});
};
    QNetworkRequest notesReq(QUrl(hostNotes + "/javaPatchNotes.json"));
    notesReq.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
    auto* notesReply = nam->get(notesReq);

                QObject::connect(notesReply, &QNetworkReply::finished, dlg, [notesReply, ver, wikiUrl, renderCleanHtml, loadFromWiki]() {
        notesReply->deleteLater();
        if (notesReply->error() == QNetworkReply::NoError) {
            const auto entries = QJsonDocument::fromJson(notesReply->readAll()).object()["entries"].toArray();
            for (const auto& val : entries) {
                const auto entry = val.toObject();
                if (entry["version"].toString() == ver) {
                    const QString title = entry["title"].toString();
                    const QString body = entry["body"].toString();
                    if (!body.isEmpty()) {
                        renderCleanHtml(title.isEmpty() ? QString("Официальный патчноут Mojang") : title, wikiUrl, body);
                        return;
                    }
                }
            }
        }
        loadFromWiki();
    });

    dlg->show();
}



































