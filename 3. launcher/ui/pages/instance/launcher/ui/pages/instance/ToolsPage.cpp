#include "../../../../ToolsPage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QGroupBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDirIterator>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include "minecraft/PackProfile.h"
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
QString findLauncherJava21(MinecraftInstance* inst);
QString findLauncherJavaForVersion(MinecraftInstance* inst, int minJava)
{
    if (minJava <= 0 || minJava >= 17)
        return findLauncherJava21(inst);

    QStringList searchDirs = {
        QDir::current().filePath("java"),
        QDir::current().filePath("tools/java"),
        QCoreApplication::applicationDirPath() + "/java",
        QCoreApplication::applicationDirPath() + "/tools/java"
    };
    for (const auto& base : searchDirs) {
        if (!QDir(base).exists()) continue;
        QDirIterator it(base, {"javaw.exe"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QString found = QDir::toNativeSeparators(it.next());
            if (found.contains("1.8") || found.contains("jre8") || found.contains("jdk8") || found.contains("java-8"))
                return found;
        }
    }
    return findLauncherJava21(inst);
}
QString findLauncherJava21(MinecraftInstance* inst)
{
    QStringList candidates;
    if (inst && inst->settings())
        candidates << inst->settings()->get("JavaPath").toString();
    if (APPLICATION && APPLICATION->settings())
        candidates << APPLICATION->settings()->get("JavaPath").toString();

    for (const auto& c : candidates) {
        if (!c.isEmpty() && QFile::exists(c)) {
            QFileInfo fi(c);
            QString javaw = fi.dir().filePath("javaw.exe");
            return QFile::exists(javaw) ? QDir::toNativeSeparators(javaw) : QDir::toNativeSeparators(c);
        }
    }

    QStringList searchDirs = {
        QDir::current().filePath("java"),
        QDir::current().filePath("tools/java"),
        QCoreApplication::applicationDirPath() + "/java",
        QCoreApplication::applicationDirPath() + "/tools/java"
    };

    for (const auto& base : searchDirs) {
        if (!QDir(base).exists())
            continue;
        QDirIterator it(base, {"javaw.exe"}, QDir::Files, QDirIterator::Subdirectories);
        QString fallback;
        while (it.hasNext()) {
            QString found = QDir::toNativeSeparators(it.next());
            if (found.contains("21") || found.contains("17"))
                return found;
            fallback = found;
        }
        if (!fallback.isEmpty())
            return fallback;
    }

    return QString();
}

void getLocalizedJavaWarning(const QString& lang, QString& title, QString& text)
{
    if (lang.startsWith("ru", Qt::CaseInsensitive)) {
        title = QStringLiteral("Смена версии Java");
        text = QStringLiteral("Для работы этой утилиты требуется Java 21. Используемая версия Java будет изменена (загрузится портативная Java 21).\n\nПродолжить?");
    } else if (lang.startsWith("uk", Qt::CaseInsensitive)) {
        title = QStringLiteral("Зміна версії Java");
        text = QStringLiteral("Для роботи цієї утиліти потрібна Java 21. Використовувана версія Java буде змінена (завантажиться портативна Java 21).\n\nПродовжити?");
    } else if (lang.startsWith("be", Qt::CaseInsensitive)) {
        title = QStringLiteral("Змена версіі Java");
        text = QStringLiteral("Для працы гэтай утыліты патрэбна Java 21. Выкарыстоўваемая версія Java будзе зменена (спампуецца партатыўная Java 21).\n\nПрацягнуць?");
    } else if (lang.startsWith("es", Qt::CaseInsensitive)) {
        title = QStringLiteral("Cambio de versión de Java");
        text = QStringLiteral("Esta herramienta requiere Java 21. Se cambiará la versión de Java utilizada (se descargará Java 21 portátil).\n\n¿Continuar?");
    } else if (lang.startsWith("de", Qt::CaseInsensitive)) {
        title = QStringLiteral("Java-Version ändern");
        text = QStringLiteral("Dieses Tool benötigt Java 21. Die verwendete Java-Version wird geändert (portables Java 21 wird heruntergeladen).\n\nFortfahren?");
    } else if (lang.startsWith("fr", Qt::CaseInsensitive)) {
        title = QStringLiteral("Changement de version Java");
        text = QStringLiteral("Cet outil nécessite Java 21. La version de Java utilisée va être modifiée (Java 21 portable sera téléchargé).\n\nContinuer ?");
    } else if (lang.startsWith("pt", Qt::CaseInsensitive)) {
        title = QStringLiteral("Alteração da versão do Java");
        text = QStringLiteral("Esta ferramenta requer Java 21. A versão do Java utilizada será alterada (o Java 21 portátil será baixado).\n\nContinuar?");
    } else if (lang.startsWith("zh", Qt::CaseInsensitive)) {
        title = QStringLiteral("更改 Java 版本");
        text = QStringLiteral("此工具需要 Java 21。所使用的 Java 版本将会更改（将下载便携版 Java 21）。\n\n是否继续？");
    } else {
        title = QObject::tr("Java Version Change");
        text = QObject::tr("This tool requires Java 21. The Java version used will be changed (portable Java 21 will be downloaded).\n\nProceed?");
    }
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
    QString dir = QDir(m_inst->instanceRoot()).filePath("tools");
    QDir().mkpath(dir);
    return dir;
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
        m_catalogData = doc.object()["tools"].toArray();
        m_catalogList->clear();
QString mcVer = (m_inst && m_inst->getPackProfile()) ? m_inst->getPackProfile()->getComponentVersion("net.minecraft") : QString();
        int javaVer = (m_inst && m_inst->settings()) ? m_inst->settings()->get("JavaVersion").toInt() : 0;
        QList<QListWidgetItem*> compatItems, otherItems;
        for (const auto& val : m_catalogData) {
            auto obj = val.toObject();
            QJsonArray mcList = obj["mcVersions"].toArray();
            int minJ = obj["minJava"].toInt();
            bool mcOk = mcList.isEmpty();
            for (const auto& v : mcList) {
                if (mcVer.startsWith(v.toString(), Qt::CaseInsensitive)) { mcOk = true; break; }
            }
            bool javaOk = (minJ == 0 || javaVer == 0 || javaVer >= minJ);
            bool isCompat = (mcOk && javaOk);

            QString badge = isCompat ? QString("★ [%1] ").arg(mcVer.isEmpty() ? "OK" : mcVer) : QString("[Другая версия] ");
            auto* item = new QListWidgetItem(
                QString("%1%2 (%3)\n%4").arg(badge, obj["name"].toString(), obj["version"].toString(), obj["description"].toString())
            );
            item->setData(Qt::UserRole, obj);
            if (isCompat) {
                item->setForeground(QColor("#7ee787"));
                compatItems.append(item);
            } else {
                otherItems.append(item);
            }
        }
        for (auto* it : compatItems) m_catalogList->addItem(it);
        for (auto* it : otherItems) m_catalogList->addItem(it);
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

    QString lang = APPLICATION->settings()->get("Language").toString();
    if (lang.isEmpty())
        lang = QLocale().name();

    int minJava = obj["minJava"].toInt();
if (minJava == 0 && filename.endsWith(".jar", Qt::CaseInsensitive))
    minJava = 17;
if (filename.endsWith(".jar", Qt::CaseInsensitive) && minJava >= 17 && findLauncherJava21(m_inst).isEmpty()) {

        QString jTitle, jText;
        getLocalizedJavaWarning(lang, jTitle, jText);

        if (QMessageBox::question(this, jTitle, jText, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) {
            return;
        }

        m_downloadBtn->setEnabled(false);
        m_statusLabel->setText(tr("Downloading portable Java 21 JRE..."));
        QString jreDir = QDir::current().filePath("tools/java");
        QDir().mkpath(jreDir);
        QString zipPath = QDir(jreDir).filePath("jre21.zip");

        auto* jNam = new QNetworkAccessManager(this);
        QString apiUrl = QString("https://adoptium.net");
        QNetworkRequest jReq{QUrl(apiUrl)};
        jReq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        auto* jReply = jNam->get(jReq);
        connect(jReply, &QNetworkReply::finished, this, [this, jReply, jNam, zipPath, jreDir]() {
            jReply->deleteLater();
            jNam->deleteLater();
            m_downloadBtn->setEnabled(true);
            if (jReply->error() == QNetworkReply::NoError) {
                QFile jf(zipPath);
                if (jf.open(QIODevice::WriteOnly)) {
                    jf.write(jReply->readAll());
                    jf.close();
                    QProcess::execute("powershell", {"-NoProfile", "-Command", QString("Expand-Archive -Force '%1' '%2'").arg(zipPath, jreDir)});
                    QFile::remove(zipPath);
                    m_statusLabel->setText(tr("Java 21 installed! Downloading tool..."));
                    downloadSelected();
                    return;
                }
            }
            m_statusLabel->setText(tr("Failed to auto-download Java 21: %1").arg(jReply->errorString()));
        });
        return;
    }

    QString toolsPath = instanceToolsDir();
    QDir().mkpath(toolsPath);
    QString destPath = QDir(toolsPath).filePath(filename);

    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText(tr("Downloading %1...").arg(filename));

    auto* nam = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    auto* reply = nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, nam, destPath, filename, toolName, lang, minJava]() {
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
        }

        QString nativePath = QDir::toNativeSeparators(destPath);
        bool isToolscreen = filename.contains("toolscreen", Qt::CaseInsensitive);
        QString javaBin = findLauncherJavaForVersion(m_inst, minJava);

        if (isToolscreen) {
            QString rootJar = QDir(m_inst->instanceRoot()).filePath(filename);
            QFile::remove(rootJar);
            QFile::copy(destPath, rootJar);
            m_inst->settings()->set("OverrideCommands", true);
            m_inst->settings()->set("PreLaunchCommand", QString("\"$INST_JAVA\" -jar \"$INST_DIR/%1\"").arg(filename));
            if (!javaBin.isEmpty())
                QProcess::startDetached(javaBin, {"-jar", rootJar});
        }

            if (javaBin.isEmpty())
                javaBin = "javaw";

            QString preCmd;
            if (!isToolscreen) {
                if (filename.endsWith(".exe", Qt::CaseInsensitive)) {
                    preCmd = "cmd /c start " + QString(QChar(34)) + QString(QChar(34)) + " " + QString(QChar(34)) + nativePath + QString(QChar(34));
                } else if (filename.endsWith(".jar", Qt::CaseInsensitive)) {
                    preCmd = "cmd /c start " + QString(QChar(34)) + QString(QChar(34)) + " " + QString(QChar(34)) + javaBin + QString(QChar(34)) + " -jar " + QString(QChar(34)) + nativePath + QString(QChar(34));
                }
            }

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

    int reqJava = (path.contains("retrowrapper", Qt::CaseInsensitive) || path.contains("1.4.2")) ? 8 : 17;
QString javaBin = findLauncherJavaForVersion(m_inst, reqJava);
    if (javaBin.isEmpty())
        javaBin = "javaw";

    QString workDir = m_inst ? m_inst->gameRoot() : QString();
    if (path.endsWith(".jar", Qt::CaseInsensitive)) {
        QProcess::startDetached(javaBin, {"-jar", path}, workDir);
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




        












        
        
