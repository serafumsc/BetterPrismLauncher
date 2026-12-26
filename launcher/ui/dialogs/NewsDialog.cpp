#include "NewsDialog.h"

#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QXmlStreamReader>

#include "Application.h"
#include "BuildConfig.h"
#include "DesktopServices.h"
#include "settings/SettingsObject.h"

#include "ui_NewsDialog.h"

namespace {
struct LauncherSourceInfo {
    QString name;
    QString feedUrl;
    QString githubUrl;
    QString githubApiReleaseUrl;
    QString discordUrl;
    QString wikiUrl;
};

QList<LauncherSourceInfo> getSources()
{
    const QString gh = QStringLiteral("https://") + QStringLiteral("github.com");
    const QString apiGh = QStringLiteral("https://") + QStringLiteral("api.") + QStringLiteral("github.com");
    const QString prism = QStringLiteral("https://") + QStringLiteral("prismlauncher.org");
    const QString pinecone = QStringLiteral("https://") + QStringLiteral("pineconemc.ru");
    const QString discord = QStringLiteral("https://") + QStringLiteral("discord.gg/5kcBCvnbTp");

    return {
        {
            QStringLiteral("BetterPrismLauncher"),
            gh + QStringLiteral("/serafumsc/BetterPrismLauncher/releases.atom"),
            gh + QStringLiteral("/serafumsc/BetterPrismLauncher"),
            apiGh + QStringLiteral("/repos/serafumsc/BetterPrismLauncher/releases/latest"),
            discord,
            QStringLiteral("https://minecraft.wiki"),
        },
        {
            QStringLiteral("PrismLauncher"),
            prism + QStringLiteral("/feed/feed.xml"),
            gh + QStringLiteral("/PrismLauncher/PrismLauncher"),
            apiGh + QStringLiteral("/repos/PrismLauncher/PrismLauncher/releases/latest"),
            prism + QStringLiteral("/discord"),
            prism + QStringLiteral("/wiki/"),
        },
        {
            QStringLiteral("PineconeMC"),
            gh + QStringLiteral("/ElyPrismLauncher/Launcher/releases.atom"),
            gh + QStringLiteral("/ElyPrismLauncher/Launcher"),
            apiGh + QStringLiteral("/repos/ElyPrismLauncher/Launcher/releases/latest"),
            discord,
            prism + QStringLiteral("/wiki/"),
        },
    };
}

QList<NewsEntryPtr> parseFeedXml(const QByteArray& data)
{
    QList<NewsEntryPtr> result;
    QXmlStreamReader xml(data);

    bool inEntry = false;
    QString title;
    QString link;
    QString content;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const auto tag = xml.name();
            if (tag == QStringLiteral("item") || tag == QStringLiteral("entry")) {
                inEntry = true;
                title.clear();
                link.clear();
                content.clear();
            } else if (inEntry) {
                if (tag == QStringLiteral("title")) {
                    title = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
                } else if (tag == QStringLiteral("link")) {
                    const QString href = xml.attributes().value(QStringLiteral("href")).toString();
                    if (!href.isEmpty())
                        link = href;
                    else
                        link = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
                } else if (tag == QStringLiteral("description") || tag == QStringLiteral("content") || tag == QStringLiteral("summary")) {
                    const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
                    if (!text.isEmpty() && (content.isEmpty() || tag == QStringLiteral("content") || tag == QStringLiteral("description")))
                        content = text;
                }
            }
        } else if (xml.isEndElement()) {
            const auto tag = xml.name();
            if ((tag == QStringLiteral("item") || tag == QStringLiteral("entry")) && inEntry) {
                if (!title.isEmpty()) {
                    auto entry = std::make_shared<NewsEntry>();
                    entry->title = title;
                    entry->link = link;
                    entry->content = content.isEmpty() ? QStringLiteral("<p>%1</p>").arg(title) : content;
                    result.append(entry);
                }
                inEntry = false;
            }
        }
    }
    return result;
}
}  // namespace

NewsDialog::NewsDialog(QList<NewsEntryPtr> entries, QWidget* parent)
    : QDialog(parent), ui(new Ui::NewsDialog()), m_nam(new QNetworkAccessManager(this)), m_initialEntries(entries)
{
    ui->setupUi(this);
    setWindowTitle(tr("News & Updates — BetterPrismLauncher / PrismLauncher / PineconeMC"));

    auto* topBarLayout = new QHBoxLayout();
    m_sourceTabs = new QTabBar(this);
    m_sourceTabs->setExpanding(false);
    for (const auto& src : getSources()) {
        m_sourceTabs->addTab(src.name);
    }

    m_githubBtn = new QPushButton(tr("GitHub"), this);
    m_discordBtn = new QPushButton(tr("Discord"), this);
    m_wikiBtn = new QPushButton(tr("Wiki"), this);
    m_updateBtn = new QPushButton(tr("Обновить"), this);

    topBarLayout->addWidget(m_sourceTabs);
    topBarLayout->addStretch();
    topBarLayout->addWidget(m_githubBtn);
    topBarLayout->addWidget(m_discordBtn);
    topBarLayout->addWidget(m_wikiBtn);
    topBarLayout->addWidget(m_updateBtn);

    ui->verticalLayout->insertLayout(0, topBarLayout);

    connect(m_sourceTabs, &QTabBar::currentChanged, this, &NewsDialog::onSourceTabChanged);
    connect(m_githubBtn, &QPushButton::clicked, this, [this]() {
        const auto sources = getSources();
        const int idx = m_sourceTabs->currentIndex();
        if (idx >= 0 && idx < sources.size())
            DesktopServices::openUrl(QUrl(sources[idx].githubUrl));
    });
    connect(m_discordBtn, &QPushButton::clicked, this, [this]() {
        const auto sources = getSources();
        const int idx = m_sourceTabs->currentIndex();
        if (idx >= 0 && idx < sources.size())
            DesktopServices::openUrl(QUrl(sources[idx].discordUrl));
    });
    connect(m_wikiBtn, &QPushButton::clicked, this, [this]() {
        const auto sources = getSources();
        const int idx = m_sourceTabs->currentIndex();
        if (idx >= 0 && idx < sources.size())
            DesktopServices::openUrl(QUrl(sources[idx].wikiUrl));
    });
    connect(m_updateBtn, &QPushButton::clicked, this, &NewsDialog::onUpdateClicked);

    connect(ui->articleListWidget, &QListWidget::currentTextChanged, this, &NewsDialog::selectedArticleChanged);
    connect(ui->toggleListButton, &QPushButton::clicked, this, &NewsDialog::toggleArticleList);

    m_article_list_hidden = ui->articleListWidget->isHidden();

    connect(this, &QDialog::finished, this, [this]() {
        APPLICATION->settings()->set("NewsGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    });
    const QByteArray base64Geometry = APPLICATION->settings()->get("NewsGeometry").toString().toUtf8();
    restoreGeometry(QByteArray::fromBase64(base64Geometry));

    onSourceTabChanged(0);
}

NewsDialog::~NewsDialog()
{
    delete ui;
}

void NewsDialog::populateEntries(const QList<NewsEntryPtr>& entries)
{
    ui->articleListWidget->blockSignals(true);
    ui->articleListWidget->clear();
    m_entries.clear();

    for (const auto& entry : entries) {
        if (!entry || entry->title.isEmpty())
            continue;
        ui->articleListWidget->addItem(entry->title);
        m_entries.insert(entry->title, entry);
    }
    ui->articleListWidget->blockSignals(false);

    if (ui->articleListWidget->count() > 0) {
        auto first_item = ui->articleListWidget->item(0);
        ui->articleListWidget->setCurrentItem(first_item);
        first_item->setSelected(true);
        selectedArticleChanged(first_item->text());
    } else {
        ui->articleTitleLabel->setText(tr("No entries found"));
        ui->currentArticleContentBrowser->setText(tr("<p>No news or releases loaded for this source yet.</p>"));
    }
}

void NewsDialog::onSourceTabChanged(int index)
{
    const auto sources = getSources();
    if (index < 0 || index >= sources.size())
        return;

    m_updateBtn->setText(tr("Обновить %1").arg(sources[index].name));
    loadFeedForSource(index);
}

void NewsDialog::loadFeedForSource(int index)
{
    const auto sources = getSources();
    if (index < 0 || index >= sources.size())
        return;

    const auto& src = sources[index];
    ui->articleTitleLabel->setText(tr("Loading %1...").arg(src.name));
    ui->currentArticleContentBrowser->setText(tr("<p>Fetching news and releases for <b>%1</b>...</p>").arg(src.name));

    QNetworkRequest req{ QUrl(src.feedUrl) };
    req.setHeader(QNetworkRequest::UserAgentHeader, BuildConfig.USER_AGENT);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    auto* reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, index]() {
        reply->deleteLater();
        if (m_sourceTabs->currentIndex() != index)
            return;

        if (reply->error() != QNetworkReply::NoError) {
            if (index == 2 && !m_initialEntries.isEmpty()) {
                populateEntries(m_initialEntries);
            } else {
                ui->articleListWidget->clear();
                m_entries.clear();
                ui->articleTitleLabel->setText(tr("Failed to load feed"));
                ui->currentArticleContentBrowser->setText(
                    tr("<p>Could not load feed: %1</p>").arg(reply->errorString().toHtmlEscaped()));
            }
            return;
        }

        const auto parsed = parseFeedXml(reply->readAll());
        if (!parsed.isEmpty()) {
            populateEntries(parsed);
        } else if (index == 2 && !m_initialEntries.isEmpty()) {
            populateEntries(m_initialEntries);
        } else {
            populateEntries({});
        }
    });
}

void NewsDialog::onUpdateClicked()
{
const auto sources = getSources();
const int idx = m_sourceTabs->currentIndex();
if (idx < 0 || idx >= sources.size())
return;
const auto& src = sources[idx];
loadFeedForSource(idx);
QNetworkRequest req{ QUrl(src.githubApiReleaseUrl) };
req.setHeader(QNetworkRequest::UserAgentHeader, BuildConfig.USER_AGENT);
req.setRawHeader("Accept", "application/vnd.github+json");
req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
auto* reply = m_nam->get(req);
connect(reply, &QNetworkReply::finished, this, [this, reply, src]() {
reply->deleteLater();
if (reply->error() != QNetworkReply::NoError) {
QMessageBox::information(
this, tr("Проверка обновлений — %1").arg(src.name),
tr("Не удалось получить список релизов с GitHub (%1).\nОткрыть страницу релизов вручную?")
.arg(reply->errorString()));
return;
}
const auto doc = QJsonDocument::fromJson(reply->readAll());
const auto obj = doc.object();
const QString tag = obj.value(QStringLiteral("tag_name")).toString();
const QString htmlUrl = obj.value(QStringLiteral("html_url")).toString();
const QString body = obj.value(QStringLiteral("body")).toString();
if (tag.isEmpty()) {
DesktopServices::openUrl(QUrl(src.githubUrl + QStringLiteral("/releases")));
return;
}
const auto btn = QMessageBox::question(
this, tr("Обновление %1").arg(src.name),
tr("Последний доступный релиз %1: %2\n\nОткрыть страницу скачивания?").arg(src.name, tag),
QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
if (btn == QMessageBox::Yes) {
DesktopServices::openUrl(QUrl(htmlUrl.isEmpty() ? (src.githubUrl + QStringLiteral("/releases")) : htmlUrl));
}
Q_UNUSED(body);
});
}
void NewsDialog::selectedArticleChanged(const QString& new_title)
{
auto it = m_entries.constFind(new_title);
if (it == m_entries.constEnd() || !it.value())
return;
auto article_entry = it.value();
ui->articleTitleLabel->setText(QString("<a href='%1'>%2</a>").arg(article_entry->link, new_title));
ui->currentArticleContentBrowser->setText(article_entry->content);
ui->currentArticleContentBrowser->flush();
}
void NewsDialog::toggleArticleList()
{
m_article_list_hidden = !m_article_list_hidden;
ui->articleListWidget->setHidden(m_article_list_hidden);
if (m_article_list_hidden)
ui->toggleListButton->setText(tr("Show article list"));
else
ui->toggleListButton->setText(tr("Hide article list"));
}
void NewsDialog::selectSourceTab(int index)
{
if (m_sourceTabs && index >= 0 && index < m_sourceTabs->count()) {
m_sourceTabs->setCurrentIndex(index);
}
}
