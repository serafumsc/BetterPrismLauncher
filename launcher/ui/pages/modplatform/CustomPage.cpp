// SPDX-License-Identifier: GPL-3.0-only
/*
• Prism Launcher - Minecraft Launcher
• Copyright (C) 2022 Sefa Eyeoglu contact@scrumplex.net
• This program is free software: you can redistribute it and/or modify
• it under the terms of the GNU General Public License as published by
• the Free Software Foundation, version 3.
• This program is distributed in the hope that it will be useful,
• but WITHOUT ANY WARRANTY; without even the implied warranty of
• MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
• GNU General Public License for more details.
• You should have received a copy of the GNU General Public License
• along with this program.  If not, see https://gnu.org/licenses/.
• This file incorporates work covered by the following copyright and
• permission notice:
• Copyright 2013-2021 MultiMC Contributors
• Licensed under the Apache License, Version 2.0 (the "License");
• you may not use this file except in compliance with the License.
• You may obtain a copy of the License at
•  http://www.apache.org/licenses/LICENSE-2.0
• Unless required by applicable law or agreed to in writing, software
• distributed under the License is distributed on an "AS IS" BASIS,
• WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
• See the License for the specific language governing permissions and
• limitations under the License.
*/
#include "CustomPage.h"
#include "ui_CustomPage.h"
#include <QDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabBar>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>
#include "Application.h"
#include "meta/Index.h"
#include "minecraft/VanillaInstanceCreationTask.h"
#include "DesktopServices.h"
#include "Filter.h"
#include "VersionProxyModel.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "ui/dialogs/NewInstanceDialog.h"
CustomPage::CustomPage(NewInstanceDialog* dialog, QWidget* parent) : QWidget(parent), dialog(dialog), ui(new Ui::CustomPage)
{
ui->setupUi(this);
connect(ui->refreshBtn, &QPushButton::clicked, this, &CustomPage::refresh);
connect(ui->officialChangelogBtn, &QPushButton::clicked, this, &CustomPage::openOfficialChangelog);
connect(ui->internalChangelogBtn, &QPushButton::clicked, this, &CustomPage::openInternalChangelog);
connect(ui->alphaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->betaFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->snapshotFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->releaseFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->experimentsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->betacraftFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->omniarchiveFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->aprilFoolsFilter, &QCheckBox::stateChanged, this, &CustomPage::filterChanged);
connect(ui->versionSearchEdit, &QLineEdit::textChanged, this, &CustomPage::filterChanged);
connect(ui->versionList, &VersionSelectWidget::selectedVersionChanged, this, &CustomPage::setSelectedVersion);
ui->versionList->initialize(APPLICATION->metadataIndex()->get("net.minecraft").get());
filterChanged();
}
CustomPage::~CustomPage()
{
delete ui;
}
bool CustomPage::shouldDisplay() const
{
return true;
}
void CustomPage::setSelectedVersion(BaseVersion::Ptr version)
{
m_selectedVersion = version;
if (m_selectedVersion) {
dialog->setSuggestedPack(m_selectedVersion->name(), new VanillaCreationTask(m_selectedVersion));
} else {
    dialog->setSuggestedPack();
}
updateChangelogButtons();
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
out << "(betacraft|old_alpha|old_beta)";
if (ui->omniarchiveFilter->isChecked())
out << "(omniarchive|old_alpha|old_beta)";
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
namespace {
QString normalizeWikiPageTitle(const QString& rawVer)
{
QString clean = rawVer.trimmed();
clean.remove("-lwjgl3", Qt::CaseInsensitive);
clean.remove(QRegularExpression("^omni[-]", QRegularExpression::CaseInsensitiveOption));
clean.remove(QRegularExpression("^betacraft[-]", QRegularExpression::CaseInsensitiveOption));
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
return "Java_Edition_" + clean;}
}  // namespace
void CustomPage::openOfficialChangelog()
{
if (!m_selectedVersion)
return;
const QString ver = m_selectedVersion->descriptor();
const QString type = m_selectedVersion->typeString();
const QString wikiPage = normalizeWikiPageTitle(ver);
const QString hostWiki = QStringLiteral("https://") + QStringLiteral("minecraft.wiki");
const QString omniCatalog = QStringLiteral("https://") + QStringLiteral("omniarchive.net") + QStringLiteral("/index.html");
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
    const QString omniUrl = QStringLiteral("https://") + QStringLiteral("omniarchive.net") + QStringLiteral("/index.html");
    const QString hostWiki = QStringLiteral("https://") + QStringLiteral("minecraft.wiki");
    const QString wikiUrl = hostWiki + "/w/" + wikiPage;

    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(tr("Подробный ченджлог — Minecraft %1").arg(ver));
    dlg->resize(820, 620);

    auto* layout = new QVBoxLayout(dlg);
    auto* browser = new QTextBrowser(dlg);
    browser->setOpenExternalLinks(true);
    browser->setHtml(QString::fromUtf8(R"(<h3>Minecraft %1</h3><p><b>Тип:</b> %2 | <a href="%3">Открыть на Minecraft Wiki</a> | <a href="%4">Каталог Omniarchive</a></p><p>Загрузка полного списка изменений с Minecraft Wiki...</p>)")
                         .arg(ver, type, wikiUrl, omniUrl));
    layout->addWidget(browser);

    auto* nam = new QNetworkAccessManager(dlg);

    auto renderHtml = [browser, ver, type, omniUrl, hostWiki](const QString& finalPageTitle, QString htmlText) {
        const QString actualWikiUrl = hostWiki + "/w/" + finalPageTitle;
        htmlText.remove(QRegularExpression(R"(<table[^>]*class="[^"]*infobox[^"]*"[^>]*>.*?<\x2ftable>)",
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.remove(QRegularExpression(R"(<div[^>]*class="[^"]*navbox[^"]*"[^>]*>.*?<\x2fdiv>)",
                                           QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption));
        htmlText.replace(QStringLiteral("href=\"/w/"), QString("href=\"%1/w/").arg(hostWiki));
        htmlText.replace(QStringLiteral("href=\"/wiki/"), QString("href=\"%1/wiki/").arg(hostWiki));

        const QString header = QString::fromUtf8(R"(
            <style>
                body { font-family: sans-serif; line-height: 1.45; }
                h2, h3, h4 { margin-top: 14px; margin-bottom: 6px; }
                ul { margin-top: 4px; margin-bottom: 8px; }
                li { margin-bottom: 3px; }
                img { display: none; }
            </style>
            <h2>Minecraft %1 (%2)</h2>
            <p><a href="%3">Открыть статью (%4) на Minecraft Wiki</a> | <a href="%5">Каталог Omniarchive</a></p>
            <hr/>
        )").arg(ver, type, actualWikiUrl, finalPageTitle, omniUrl);

        browser->setHtml(header + htmlText);
    };

    const QString encodedPage = QString::fromUtf8(QUrl::toPercentEncoding(wikiPage));
    const QUrl apiUrl(hostWiki + "/api.php?action=parse&page=" + encodedPage + QStringLiteral("&prop=text&disableeditsection=1&redirects=1&format=json"));
    QNetworkRequest req(apiUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
    auto* reply = nam->get(req);

    QObject::connect(reply, &QNetworkReply::finished, dlg, [dlg, nam, reply, browser, ver, type, wikiUrl, omniUrl, hostWiki, wikiPage, renderHtml]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            browser->setHtml(QString::fromUtf8(R"(<h3>Minecraft %1</h3><p>Ошибка сети: %2</p><p><a href="%3">Открыть Minecraft Wiki</a> | <a href="%4">Каталог Omniarchive</a></p>)")
                                 .arg(ver, reply->errorString().toHtmlEscaped(), wikiUrl, omniUrl));
            return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto obj = doc.object();
        const QString htmlText = obj["parse"].toObject()["text"].toObject()["*"].toString();
        const QString resolvedTitle = obj["parse"].toObject()["title"].toString().replace(' ', '_');

        if (!htmlText.isEmpty()) {
            renderHtml(resolvedTitle.isEmpty() ? wikiPage : resolvedTitle, htmlText);
            return;
        }

        QString searchTerm = ver;
        searchTerm.remove("-lwjgl3", Qt::CaseInsensitive);
        const QString encSearch = QString::fromUtf8(QUrl::toPercentEncoding("Java Edition " + searchTerm));
        const QUrl searchUrl(hostWiki + "/api.php?action=query&list=search&srsearch=" + encSearch + "&srlimit=1&format=json");
        QNetworkRequest sReq(searchUrl);
        sReq.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
        auto* sReply = nam->get(sReq);

        QObject::connect(sReply, &QNetworkReply::finished, dlg, [dlg, nam, sReply, browser, ver, type, wikiUrl, omniUrl, hostWiki, renderHtml]() {
            sReply->deleteLater();
            const auto sDoc = QJsonDocument::fromJson(sReply->readAll());
            const auto arr = sDoc.object()["query"].toObject()["search"].toArray();
            if (!arr.isEmpty()) {
                const QString foundTitle = arr[0].toObject()["title"].toString().replace(' ', '_');
                if (!foundTitle.isEmpty()) {
                    const QString encFound = QString::fromUtf8(QUrl::toPercentEncoding(foundTitle));
                    const QUrl pUrl(hostWiki + "/api.php?action=parse&page=" + encFound + QStringLiteral("&prop=text&disableeditsection=1&redirects=1&format=json"));
                    QNetworkRequest pReq(pUrl);
                    pReq.setHeader(QNetworkRequest::UserAgentHeader, "BetterPrismLauncher/1.1");
                    auto* pReply = nam->get(pReq);
                    QObject::connect(pReply, &QNetworkReply::finished, dlg, [pReply, browser, ver, type, wikiUrl, omniUrl, foundTitle, renderHtml]() {
                        pReply->deleteLater();
                        const auto pDoc = QJsonDocument::fromJson(pReply->readAll());
                        const QString pHtml = pDoc.object()["parse"].toObject()["text"].toObject()["*"].toString();
                        if (!pHtml.isEmpty()) {
                            renderHtml(foundTitle, pHtml);
                            return;
                        }
                        browser->setHtml(QString::fromUtf8(R"(<h2>Minecraft %1 (%2)</h2><p>Статья не найдена на Wiki.</p><p><a href="%3">Открыть Minecraft Wiki</a> | <a href="%4">Каталог Omniarchive</a></p>)")
                                             .arg(ver, type, wikiUrl, omniUrl));
                    });
                    return;
                }
            }
            browser->setHtml(QString::fromUtf8(R"(<h2>Minecraft %1 (%2)</h2><p>Отдельная страница ченджлога не найдена.</p><p><a href="%3">Открыть Minecraft Wiki</a> | <a href="%4">Каталог Omniarchive</a></p>)")
                                 .arg(ver, type, wikiUrl, omniUrl));
        });
    });

    dlg->show();
}
void CustomPage::setSelectedLoaderVersion(BaseVersion::Ptr) {}

void CustomPage::loaderFilterChanged() {}

void CustomPage::retranslate()
{
    ui->retranslateUi(this);
}

void CustomPage::openedImpl() {}




