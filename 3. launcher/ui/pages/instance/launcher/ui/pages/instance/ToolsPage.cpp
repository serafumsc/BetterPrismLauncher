#include "../../../../ToolsPage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QGroupBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QProcess>
#include <QDesktopServices>
#include <QUrl>
#include <QMessageBox>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <cmath>

#include "Application.h"
#include "BuildConfig.h"
#include "settings/SettingsObject.h"

namespace {
QString resolveJavaBinary(MinecraftInstance* inst)
{
    QString javaPath;
    if (inst && inst->settings())
        javaPath = inst->settings()->get("JavaPath").toString();
    if (javaPath.isEmpty() && APPLICATION && APPLICATION->settings())
        javaPath = APPLICATION->settings()->get("JavaPath").toString();

    if (!javaPath.isEmpty()) {
        QFileInfo fi(javaPath);
        if (fi.exists()) {
            QString javaw = fi.dir().filePath("javaw.exe");
            if (QFile::exists(javaw))
                return QDir::toNativeSeparators(javaw);
            return QDir::toNativeSeparators(javaPath);
        }
    }
    return "javaw";
}
}  // namespace

ToolsPage::ToolsPage(MinecraftInstance* inst, QWidget* parent)
    : QWidget(parent), m_inst(inst)
{
    auto* mainLayout = new QVBoxLayout(this);
    auto* splitter = new QSplitter(Qt::Horizontal, this);

    auto* catBox = new QGroupBox(tr("Available Tools (Catalog)"), this);
    auto* catLayout = new QVBoxLayout(catBox);
    m_catalogList = new QListWidget(catBox);
    catLayout->addWidget(m_catalogList);

    auto* catBtns = new QHBoxLayout();
    auto* refreshBtn = new QPushButton(tr("Refresh"), catBox);
    m_downloadBtn = new QPushButton(tr("Download / Install"), catBox);
    catBtns->addWidget(refreshBtn);
    catBtns->addWidget(m_downloadBtn);
    catLayout->addLayout(catBtns);

    auto* instBox = new QGroupBox(tr("Installed Tools (This Instance)"), this);
    auto* instLayout = new QVBoxLayout(instBox);
    m_installedList = new QListWidget(instBox);
    instLayout->addWidget(m_installedList);

    auto* instBtns = new QHBoxLayout();
    m_launchBtn = new QPushButton(tr("Launch"), instBox);
    m_removeBtn = new QPushButton(tr("Remove"), instBox);
    auto* folderBtn = new QPushButton(tr("Open Folder"), instBox);
    instBtns->addWidget(m_launchBtn);
    instBtns->addWidget(m_removeBtn);
    instBtns->addWidget(folderBtn);
    instLayout->addLayout(instBtns);

    splitter->addWidget(catBox);
    splitter->addWidget(instBox);
    mainLayout->addWidget(splitter);

    auto* nbBox = new QGroupBox(tr("Ninjabrain Bot — Eye Measuring Sensitivity Sync"), this);
    auto* nbLayout = new QHBoxLayout(nbBox);
    m_autoSyncCheck = new QCheckBox(tr("Auto-sync sensitivity from instance options.txt on launch"), nbBox);
    m_autoSyncCheck->setChecked(true);
    m_syncBtn = new QPushButton(tr("Sync Sensitivity Now"), nbBox);
    nbLayout->addWidget(m_autoSyncCheck);
    nbLayout->addWidget(m_syncBtn);
    mainLayout->addWidget(nbBox);

    m_statusLabel = new QLabel(tr("Ready"), this);
    mainLayout->addWidget(m_statusLabel);

    connect(refreshBtn, &QPushButton::clicked, this, &ToolsPage::refreshCatalog);
    connect(m_downloadBtn, &QPushButton::clicked, this, &ToolsPage::downloadSelected);
    connect(m_launchBtn, &QPushButton::clicked, this, &ToolsPage::launchSelected);
    connect(m_removeBtn, &QPushButton::clicked, this, &ToolsPage::removeSelected);
    connect(folderBtn, &QPushButton::clicked, this, &ToolsPage::openToolsFolder);
    connect(m_syncBtn, &QPushButton::clicked, this, &ToolsPage::syncSensitivityToNinjabrain);

    reloadInstalledList();
    refreshCatalog();
}

QString ToolsPage::instanceToolsDir() const
{
    if (m_inst)
        return QDir(m_inst->instanceRoot()).filePath("tools");
    return QDir::current().filePath("tools");
}

void ToolsPage::refreshCatalog()
{
    m_statusLabel->setText(tr("Fetching tools catalog..."));
    auto* nam = new QNetworkAccessManager(this);
    QString baseUrl = BuildConfig.META_URL;
    if (!baseUrl.endsWith('/'))
        baseUrl += '/';
    QNetworkRequest req(QUrl(baseUrl + "tools/index.json"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    auto* reply = nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, nam]() {
        reply->deleteLater();
        nam->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_statusLabel->setText(tr("Catalog error: %1").arg(reply->errorString()));
            return;
        }
        auto doc = QJsonDocument::fromJson(reply->readAll());
        m_catalogData = doc.object().value("tools").toArray();
        m_catalogList->clear();
        for (const auto& val : m_catalogData) {
            auto obj = val.toObject();
            auto* item = new QListWidgetItem(
                QString("%1 (%2)\n%3").arg(obj["name"].toString(), obj["version"].toString(), obj["description"].toString()),
                m_catalogList
            );
            item->setData(Qt::UserRole, obj);
        }
        m_statusLabel->setText(tr("Loaded %1 tools").arg(m_catalogData.size()));
    });
}

void ToolsPage::downloadSelected()
{
    auto* item = m_catalogList->currentItem();
    if (!item)
        return;

    auto obj = item->data(Qt::UserRole).toJsonObject();
    QString url = obj["url"].toString();
    QString filename = obj["filename"].toString();
    QString toolName = obj["name"].toString();
    if (url.isEmpty() || filename.isEmpty())
        return;

    QString toolsPath = instanceToolsDir();
    QDir().mkpath(toolsPath);
    QString destPath = QDir(toolsPath).filePath(filename);

    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText(tr("Downloading %1...").arg(filename));

    auto* nam = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    auto* reply = nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, nam, destPath, filename, toolName]() {
        reply->deleteLater();
        nam->deleteLater();
        m_downloadBtn->setEnabled(true);

        if (reply->error() != QNetworkReply::NoError) {
            m_statusLabel->setText(tr("Download failed: %1").arg(reply->errorString()));
            return;
        }

        QFile f(destPath);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(reply->readAll());
            f.close();

            QString nativePath = QDir::toNativeSeparators(destPath);
            bool isToolscreen = filename.contains("toolscreen", Qt::CaseInsensitive);
            QString javaBin = resolveJavaBinary(m_inst);

            QString preCmd;
            if (!isToolscreen) {
                if (filename.endsWith(".exe", Qt::CaseInsensitive)) {
                    preCmd = QString("\"%1\"").arg(nativePath);
                } else if (filename.endsWith(".jar", Qt::CaseInsensitive)) {
                    preCmd = QString("\"%1\" -jar \"%2\"").arg(javaBin, nativePath);
                }
            }

            QString lang = APPLICATION->settings()->get("Language").toString();
            if (lang.isEmpty())
                lang = QLocale().name();

            if (isToolscreen) {
                QString title = tr("Run Toolscreen Installer");
                QString text = tr("Toolscreen has been downloaded. Run its installer now to attach it to this Minecraft folder?\n\n%1").arg(nativePath);
                if (lang.startsWith("ru", Qt::CaseInsensitive)) {
                    title = QStringLiteral("Запуск установщика Toolscreen");
                    text = QStringLiteral("Toolscreen скачан. Запустить его сейчас, чтобы установить в папку этого экземпляра Minecraft?\n\n%1").arg(nativePath);
                }
                if (QMessageBox::question(this, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes) {
                    if (filename.endsWith(".jar", Qt::CaseInsensitive)) {
                        QProcess::startDetached(javaBin, {"-jar", destPath}, m_inst ? m_inst->gameRoot() : QString());
                    } else {
                        QProcess::startDetached(destPath, {}, m_inst ? m_inst->gameRoot() : QString());
                    }
                }
            } else if (!preCmd.isEmpty() && m_inst && m_inst->settings()) {
                QString title = tr("Auto-launch Tool");
                QString text = tr("Add pre-launch command so \"%1\" starts automatically with the game?\n\n%2").arg(toolName, preCmd);
                if (lang.startsWith("ru", Qt::CaseInsensitive)) {
                    title = QStringLiteral("Автозапуск утилиты");
                    text = QStringLiteral("Добавить предстартовую команду, чтобы «%1» автоматически запускался вместе с игрой?\n\n%2").arg(toolName, preCmd);
                }
                if (QMessageBox::question(this, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes) {
                    if (filename.contains("ninjabrain", Qt::CaseInsensitive) && m_autoSyncCheck->isChecked()) {
                        syncSensitivityToNinjabrain();
                    }
                    auto s = m_inst->settings();
                    s->set("OverrideCommands", true);
                    QString existing = s->get("PreLaunchCommand").toString().trimmed();
                    if (existing.isEmpty()) {
                        s->set("PreLaunchCommand", preCmd);
                    } else if (!existing.contains(nativePath)) {
                        s->set("PreLaunchCommand", existing + " && " + preCmd);
                    }
                }
            }


                 m_statusLabel->setText(tr("Installed: %1").arg(filename));
            reloadInstalledList();
        }
    });
}

void ToolsPage::reloadInstalledList()
{
    m_installedList->clear();
    QDir dir(instanceToolsDir());
    if (!dir.exists())
        return;
    for (const auto& entry : dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot)) {
        auto* item = new QListWidgetItem(entry.fileName(), m_installedList);
        item->setData(Qt::UserRole, entry.absoluteFilePath());
    }
}

void ToolsPage::removeSelected()
{
    auto* item = m_installedList->currentItem();
    if (!item)
        return;

    QString path = item->data(Qt::UserRole).toString();
    QString nativePath = QDir::toNativeSeparators(path);
    QFile::remove(path);

    if (m_inst && m_inst->settings()) {
        auto s = m_inst->settings();
        QString cmd = s->get("PreLaunchCommand").toString();
        if (cmd.contains(nativePath)) {
            QStringList parts = cmd.split(" && ", Qt::SkipEmptyParts);
            QStringList kept;
            for (const auto& p : parts) {
                if (!p.contains(nativePath))
                    kept.append(p);
            }
            s->set("PreLaunchCommand", kept.join(" && "));
            if (kept.isEmpty())
                s->set("OverrideCommands", false);
        }
    }

    m_statusLabel->setText(tr("Removed: %1").arg(item->text()));
    reloadInstalledList();
}

void ToolsPage::launchSelected()
{
    auto* item = m_installedList->currentItem();
    if (!item)
        return;

    QString path = item->data(Qt::UserRole).toString();
    if (m_autoSyncCheck->isChecked() && path.contains("ninjabrain", Qt::CaseInsensitive)) {
        syncSensitivityToNinjabrain();
    }

    QString workDir = m_inst ? m_inst->gameRoot() : QString();
    if (path.endsWith(".jar", Qt::CaseInsensitive)) {
        QProcess::startDetached(resolveJavaBinary(m_inst), {"-jar", path}, workDir);
    } else if (path.endsWith(".exe", Qt::CaseInsensitive)) {
        QProcess::startDetached(path, {}, workDir);
    } else {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
}

void ToolsPage::openToolsFolder()
{
    QString toolsPath = instanceToolsDir();
    QDir().mkpath(toolsPath);
    QDesktopServices::openUrl(QUrl::fromLocalFile(QDir(toolsPath).absolutePath()));
}

double ToolsPage::readMinecraftSensitivity() const
{
    QString optPath = QDir(m_inst->gameRoot()).filePath("options.txt");
    QFile f(optPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return -1.0;

    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.startsWith("mouseSensitivity:")) {
            bool ok = false;
            double val = line.mid(QString("mouseSensitivity:").length()).toDouble(&ok);
            if (ok)
                return val;
        }
    }
    return -1.0;
}

void ToolsPage::syncSensitivityToNinjabrain()
{
    double mcSens = readMinecraftSensitivity();
    if (mcSens < 0.0) {
        m_statusLabel->setText(tr("options.txt not found or mouseSensitivity missing in this instance."));
        return;
    }

    double f = mcSens * 0.6 + 0.2;
    double step = f * f * f * 8.0 * 0.15;
    double nbSensitivity = step * (M_PI / 180.0);

#ifdef Q_OS_WIN
    QString regPath = QString("HKEY_CURRENT_USER%1Software%1JavaSoft%1Prefs%1ninjabrainbot").arg(QChar(92));
    QSettings reg(regPath, QSettings::NativeFormat);
    reg.setValue("sensitivity", QString::number(nbSensitivity, 'g', 15));
    reg.sync();
#endif

    QString settingsPath = QDir(instanceToolsDir()).filePath("settings.json");
    QFile sf(settingsPath);
    if (sf.exists() && sf.open(QIODevice::ReadOnly)) {
        auto doc = QJsonDocument::fromJson(sf.readAll());
        sf.close();
        auto obj = doc.object();
        obj["sensitivity"] = nbSensitivity;
        if (sf.open(QIODevice::WriteOnly)) {
            sf.write(QJsonDocument(obj).toJson());
            sf.close();
        }
    }

    int pct = qRound(mcSens * 200.0);
    m_statusLabel->setText(tr("Synced Ninjabrain Bot sensitivity: %1% (MC=%2)").arg(pct).arg(mcSens, 0, 'f', 4));
}

