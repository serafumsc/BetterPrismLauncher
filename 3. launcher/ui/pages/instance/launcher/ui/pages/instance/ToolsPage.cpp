#if __has_include("ToolsPage.h")
#include "ToolsPage.h"
#elif __has_include("../ToolsPage.h")
#include "../ToolsPage.h"
#elif __has_include("../../ToolsPage.h")
#include "../../ToolsPage.h"
#elif __has_include("../../../ToolsPage.h")
#include "../../../ToolsPage.h"
#else
#include "../../../../ToolsPage.h"
#endif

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
#include <QMap>

#include "Application.h"
#include "BuildConfig.h"
#include "settings/SettingsObject.h"

namespace {
QString currentLang()
{
    if (APPLICATION && APPLICATION->settings()) {
        QString cfgLang = APPLICATION->settings()->get("Language").toString();
        if (!cfgLang.isEmpty())
            return cfgLang;
    }
    return QLocale().name();
}

QString L(const QString& en)
{
    QString lang = currentLang();
    if (!lang.startsWith("ru", Qt::CaseInsensitive))
        return en;

    static const QMap<QString, QString> ru = {
        {"Ready", "Готово"},
        {"Refresh", "Обновить"},
        {"Available Tools Catalog", "Каталог доступных утилит"},
        {"Download / Install", "Скачать / Установить"},
        {"Installed Tools (This Instance)", "Установленные утилиты (этот экземпляр)"},
        {"Auto-sync sensitivity to Ninjabrain Bot", "Автосинхронизация чувствительности с Ninjabrain Bot"},
        {"Launch", "Запустить"},
        {"Open Folder", "Открыть папку"},
        {"Remove", "Удалить"},
        {"Fetching tools catalog...", "Загрузка каталога утилит..."},
        {"Java 21 Required", "Требуется Java 21"},
        {"Auto-launch Tool", "Автозапуск утилиты"}
    };
    return ru.value(en, en);
}

QString findLauncherJava21(MinecraftInstance* inst);
QString findLauncherJavaForVersion(MinecraftInstance* inst, int minJava)
{
    if (minJava <= 0 || minJava >= 17)
        return findLauncherJava21(inst);

    QStringList dirs;
    if (inst && inst->settings()) {
        QString instJava = inst->settings()->get("JavaPath").toString();
        if (!instJava.isEmpty() && QFileInfo::exists(instJava)) {
            QString low = instJava.toLower();
            if (low.contains("1.8") || low.contains("jre8") || low.contains("jdk8") || low.contains("java8"))
                return instJava;
        }
    }
    if (APPLICATION && APPLICATION->settings()) {
        QString globalJava = APPLICATION->settings()->get("JavaPath").toString();
        if (!globalJava.isEmpty() && QFileInfo::exists(globalJava)) {
            QString low = globalJava.toLower();
            if (low.contains("1.8") || low.contains("jre8") || low.contains("jdk8") || low.contains("java8"))
                return globalJava;
        }
    }
    QString baseDir = QCoreApplication::applicationDirPath();
    dirs << QDir(baseDir).filePath("java") << QDir(baseDir).filePath("../java");
    for (const QString& root : dirs) {
        if (!QDir(root).exists()) continue;
        QDirIterator it(root, QStringList() << "javaw.exe" << "java.exe" << "java", QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QString candidate = it.next();
            QString low = candidate.toLower();
            if (low.contains("1.8") || low.contains("jre8") || low.contains("jdk8") || low.contains("java8") || low.contains("temurin-8") || low.contains("zulu8"))
                return candidate;
        }
    }
    return QString();
}

QString findLauncherJava21(MinecraftInstance* inst)
{
    QStringList dirs;
    if (inst && inst->settings()) {
        QString instJava = inst->settings()->get("JavaPath").toString();
        if (!instJava.isEmpty() && QFileInfo::exists(instJava)) {
            QString low = instJava.toLower();
            if (low.contains("21") || low.contains("22") || low.contains("23") || low.contains("17"))
                return instJava;
        }
    }
    if (APPLICATION && APPLICATION->settings()) {
        QString globalJava = APPLICATION->settings()->get("JavaPath").toString();
        if (!globalJava.isEmpty() && QFileInfo::exists(globalJava)) {
            QString low = globalJava.toLower();
            if (low.contains("21") || low.contains("22") || low.contains("23") || low.contains("17"))
                return globalJava;
        }
    }
    QString baseDir = QCoreApplication::applicationDirPath();
    dirs << QDir(baseDir).filePath("java") << QDir(baseDir).filePath("../java");
    for (const QString& root : dirs) {
        if (!QDir(root).exists()) continue;
        QDirIterator it(root, QStringList() << "javaw.exe" << "java.exe" << "java", QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QString candidate = it.next();
            QString low = candidate.toLower();
            if (low.contains("21") || low.contains("22") || low.contains("23") || low.contains("17"))
                return candidate;
        }
    }
    if (inst && inst->settings()) {
        QString instJava = inst->settings()->get("JavaPath").toString();
        if (!instJava.isEmpty() && QFileInfo::exists(instJava))
            return instJava;
    }
    return QString();
}

QString getLocalizedJavaWarning(const QString& toolName, const QString& lang)
{
    if (lang.startsWith("ru", Qt::CaseInsensitive))
        return QStringLiteral("Для работы \"%1\" требуется Java 21 (или 17+), но она не найдена в настройках лаунчера.\n\nПожалуйста, скачайте Java 21 во вкладке «Настройки -> Java -> Загрузить Java» и попробуйте снова.").arg(toolName);
    if (lang.startsWith("uk", Qt::CaseInsensitive))
        return QStringLiteral("Для роботи \"%1\" потрібна Java 21 (або 17+), але її не знайдено в налаштуваннях лаунчера.\n\nБудь ласка, завантажте Java 21 у вкладці «Налаштування -> Java -> Завантажити Java» і спробуйте знову.").arg(toolName);
    return QStringLiteral("\"%1\" requires Java 21 (or 17+), which was not found in your launcher settings.\n\nPlease download Java 21 in Settings -> Java -> Download Java and try again.").arg(toolName);
}

void applyInstancePreLaunchCommand(MinecraftInstance* inst, const QString& cmd)
{
    if (!inst || !inst->settings())
        return;
    auto s = inst->settings();
    s->set("OverrideCommands", true);
    s->set("PreLaunchCommand", cmd);
}
} // namespace
ToolsPage::ToolsPage(MinecraftInstance* inst, QWidget* parent)
    : QWidget(parent), m_inst(inst)
{
    auto* mainLayout = new QVBoxLayout(this);

    auto* topBar = new QHBoxLayout();
    m_statusLabel = new QLabel(L("Ready"), this);
    m_refreshBtn = new QPushButton(L("Refresh"), this);
    topBar->addWidget(m_statusLabel, 1);
    topBar->addWidget(m_refreshBtn);
    mainLayout->addLayout(topBar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    auto* leftBox = new QGroupBox(L("Available Tools Catalog"), splitter);
    auto* leftLayout = new QVBoxLayout(leftBox);
    m_catalogList = new QListWidget(leftBox);
    m_downloadBtn = new QPushButton(L("Download / Install"), leftBox);
    m_downloadBtn->setEnabled(false);
    leftLayout->addWidget(m_catalogList);
    leftLayout->addWidget(m_downloadBtn);

    auto* rightBox = new QGroupBox(L("Installed Tools (This Instance)"), splitter);
    auto* rightLayout = new QVBoxLayout(rightBox);
    m_installedList = new QListWidget(rightBox);
    m_autoSyncCheck = new QCheckBox(L("Auto-sync sensitivity to Ninjabrain Bot"), rightBox);
    m_autoSyncCheck->setChecked(true);

    auto* rightBtns = new QHBoxLayout();
    m_launchBtn = new QPushButton(L("Launch"), rightBox);
    m_openFolderBtn = new QPushButton(L("Open Folder"), rightBox);
    m_removeBtn = new QPushButton(L("Remove"), rightBox);
    rightBtns->addWidget(m_launchBtn);
    rightBtns->addWidget(m_openFolderBtn);
    rightBtns->addWidget(m_removeBtn);

    rightLayout->addWidget(m_installedList);
    rightLayout->addWidget(m_autoSyncCheck);
    rightLayout->addLayout(rightBtns);

    splitter->addWidget(leftBox);
    splitter->addWidget(rightBox);
    mainLayout->addWidget(splitter, 1);

    connect(m_refreshBtn, &QPushButton::clicked, this, &ToolsPage::refreshCatalog);
    connect(m_downloadBtn, &QPushButton::clicked, this, &ToolsPage::downloadSelected);
    connect(m_launchBtn, &QPushButton::clicked, this, &ToolsPage::launchSelected);
    connect(m_openFolderBtn, &QPushButton::clicked, this, &ToolsPage::openToolsFolder);
    connect(m_removeBtn, &QPushButton::clicked, this, &ToolsPage::removeSelected);
    connect(m_catalogList, &QListWidget::currentRowChanged, this, [this](int row) {
        m_downloadBtn->setEnabled(row >= 0);
    });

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
    m_statusLabel->setText(L("Fetching tools catalog..."));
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
        QJsonArray rawArr = doc.object()["tools"].toArray();
        m_catalogList->clear();
        QString mcVer = (m_inst && m_inst->getPackProfile()) ? m_inst->getPackProfile()->getComponentVersion("net.minecraft") : QString();
        int javaVer = (m_inst && m_inst->settings()) ? m_inst->settings()->get("JavaVersion").toInt() : 0;
        QJsonArray sortedArr;
        QList<QListWidgetItem*> compatItems, otherItems;
        QJsonArray compatObjs, otherObjs;
        for (const auto& val : rawArr) {
            auto obj = val.toObject();
            QString name = obj["name"].toString();
            QString ver = obj["version"].toString();
            QString desc = obj["description"].toString();
            int minJava = obj["minJava"].toInt();
            bool rec = obj["recommended"].toBool();
            QJsonArray mcArr = obj["mcVersions"].toArray();
            bool verMatch = mcArr.isEmpty();
            if (!verMatch && !mcVer.isEmpty()) {
                for (const auto& v : mcArr) {
                    if (mcVer.startsWith(v.toString())) { verMatch = true; break; }
                }
            }
            bool javaOk = (minJava <= 0 || javaVer == 0 || javaVer >= minJava);
            bool isCompat = verMatch && javaOk;
            QString prefix = isCompat ? (rec ? QStringLiteral("★ [Recommended] ") : QStringLiteral("✓ ")) : QStringLiteral("  ");
            QString label = QString("%1%2 (%3)\n    %4").arg(prefix, name, ver, desc);
            auto* item = new QListWidgetItem(label);
            if (isCompat) {
                item->setForeground(QColor(46, 160, 67));
                compatItems.append(item);
                compatObjs.append(obj);
            } else {
                otherItems.append(item);
                otherObjs.append(obj);
            }
        }
        for (int i = 0; i < compatItems.size(); ++i) {
            m_catalogList->addItem(compatItems[i]);
            sortedArr.append(compatObjs[i]);
        }
        for (int i = 0; i < otherItems.size(); ++i) {
            m_catalogList->addItem(otherItems[i]);
            sortedArr.append(otherObjs[i]);
        }
        m_catalogData = sortedArr;
        bool isRu = currentLang().startsWith("ru", Qt::CaseInsensitive);
        m_statusLabel->setText(isRu ? QStringLiteral("Загружено утилит: %1").arg(m_catalogData.size())
                                    : tr("Loaded %1 tools").arg(m_catalogData.size()));
    });
}
void ToolsPage::downloadSelected()
{
    int row = m_catalogList->currentRow();
    if (row < 0 || row >= m_catalogData.size())
        return;

    auto obj = m_catalogData[row].toObject();
    QString toolName = obj["name"].toString();
    QString urlStr = obj["url"].toString();
    QString filename = obj["filename"].toString();
    int minJava = obj["minJava"].toInt();
    if (filename.isEmpty())
        filename = QUrl(urlStr).fileName();

    QString lang = currentLang();

    if (minJava >= 17 && findLauncherJava21(m_inst).isEmpty()) {
        QMessageBox::warning(this, L("Java 21 Required"), getLocalizedJavaWarning(toolName, lang));
        return;
    }

    QString destPath = QDir(instanceToolsDir()).filePath(filename);
    bool isRu = lang.startsWith("ru", Qt::CaseInsensitive);
    m_statusLabel->setText(isRu ? QStringLiteral("Скачивание %1...").arg(filename)
                                : tr("Downloading %1...").arg(filename));
    m_downloadBtn->setEnabled(false);

    auto* nam = new QNetworkAccessManager(this);
    QNetworkRequest req{QUrl(urlStr)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    auto* reply = nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, nam, destPath, filename, toolName, lang, minJava]() {
        reply->deleteLater();
        nam->deleteLater();
        m_downloadBtn->setEnabled(true);

        bool isRu = lang.startsWith("ru", Qt::CaseInsensitive);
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
        bool isMCEdit = filename.contains("mcedit", Qt::CaseInsensitive);
        bool isAmulet = filename.contains("amulet", Qt::CaseInsensitive);
        QString javaBin = findLauncherJavaForVersion(m_inst, minJava);

        if (isToolscreen && m_inst && m_inst->settings()) {
            QString rootJar = QDir(m_inst->instanceRoot()).filePath(filename);
            QFile::remove(rootJar);
            QFile::copy(destPath, rootJar);
            QString cmd = QStringLiteral("\"$INST_JAVA\" -jar \"$INST_DIR/Toolscreen.jar\"");
            applyInstancePreLaunchCommand(m_inst, cmd);
            if (!javaBin.isEmpty())
                QProcess::startDetached(javaBin, {"-jar", rootJar}, m_inst->instanceRoot());
            QMessageBox::information(this,
                isRu ? QStringLiteral("Toolscreen установлен") : QStringLiteral("Toolscreen Installed"),
                isRu ? QStringLiteral("Предстартовая команда автоматически добавлена:\n%1\n\nЕсли вкладка «Параметры» сейчас открыта, закройте и заново откройте окно экземпляра, чтобы увидеть её.").arg(cmd)
                     : QStringLiteral("Pre-launch command added:\n%1\n\nReopen the instance window if Settings tab is currently open.").arg(cmd));
        } else if ((isMCEdit || isAmulet) && filename.endsWith(".zip", Qt::CaseInsensitive)) {
            QString extractDir = QDir(instanceToolsDir()).filePath(isMCEdit ? "MCEdit" : "Amulet");
            QDir().mkpath(extractDir);
            QString psCmd = QString("Expand-Archive -Force -LiteralPath '%1' -DestinationPath '%2'")
                                .arg(nativePath, QDir::toNativeSeparators(extractDir));
            QProcess::execute("powershell", QStringList() << "-NoProfile" << "-Command" << psCmd);
            if (isMCEdit && APPLICATION && APPLICATION->settings()) {
                QDirIterator it(extractDir, QStringList() << "mcedit.exe" << "mcedit2.exe", QDir::Files, QDirIterator::Subdirectories);
                if (it.hasNext())
                    APPLICATION->settings()->set("MCEditPath", it.next());
            }
        }

        if (javaBin.isEmpty())
            javaBin = "javaw";

        QString preCmd;
        if (!isToolscreen && !isMCEdit && !isAmulet) {
            if (filename.endsWith(".exe", Qt::CaseInsensitive)) {
                preCmd = "cmd /c start " + QString(QChar(34)) + QString(QChar(34)) + " " + QString(QChar(34)) + nativePath + QString(QChar(34));
            } else if (filename.endsWith(".jar", Qt::CaseInsensitive)) {
                preCmd = "cmd /c start " + QString(QChar(34)) + QString(QChar(34)) + " " + QString(QChar(34)) + javaBin + QString(QChar(34)) + " -jar " + QString(QChar(34)) + nativePath + QString(QChar(34));
            }
        }

        if (!isToolscreen && !preCmd.isEmpty() && m_inst && m_inst->settings()) {
            QString title = L("Auto-launch Tool");
            QString text = isRu
                ? QStringLiteral("Добавить предстартовую команду, чтобы «%1» автоматически запускался вместе с игрой?\n\n%2").arg(toolName, preCmd)
                : tr("Add pre-launch command so \"%1\" starts automatically with the game?\n\n%2").arg(toolName, preCmd);
            if (QMessageBox::question(this, title, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) == QMessageBox::Yes) {
                if (filename.contains("ninjabrain", Qt::CaseInsensitive) && m_autoSyncCheck->isChecked()) {
                    syncSensitivityToNinjabrain();
                }
                QString existing = m_inst->settings()->get("PreLaunchCommand").toString().trimmed();
                QString finalCmd = existing.isEmpty() ? preCmd : (existing.contains(nativePath) ? existing : existing + " && " + preCmd);
                applyInstancePreLaunchCommand(m_inst, finalCmd);
            }
        }

        m_statusLabel->setText(isRu ? QStringLiteral("Установлено: %1").arg(filename)
                                    : tr("Installed: %1").arg(filename));
        reloadInstalledList();
    });
}

void ToolsPage::reloadInstalledList()
{
    m_installedList->clear();
    QDir dir(instanceToolsDir());
    auto files = dir.entryList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto& f : files) {
        m_installedList->addItem(f);
    }
}

void ToolsPage::removeSelected()
{
    auto* item = m_installedList->currentItem();
    if (!item) return;
    QString path = QDir(instanceToolsDir()).filePath(item->text());
    QFile::remove(path);
    reloadInstalledList();
    bool isRu = currentLang().startsWith("ru", Qt::CaseInsensitive);
    m_statusLabel->setText(isRu ? QStringLiteral("Удалено: %1").arg(item->text())
                                : tr("Removed: %1").arg(item->text()));
}

void ToolsPage::launchSelected()
{
    auto* item = m_installedList->currentItem();
    if (!item) return;
    QString path = QDir(instanceToolsDir()).filePath(item->text());
    if (path.endsWith(".jar", Qt::CaseInsensitive)) {
        int reqJava = (path.contains("retrowrapper", Qt::CaseInsensitive) || path.contains("1.4.2")) ? 8 : 17;
        QString javaBin = findLauncherJavaForVersion(m_inst, reqJava);
        if (javaBin.isEmpty())
            javaBin = "javaw";
        QString workDir = m_inst ? m_inst->gameRoot() : QString();
        QProcess::startDetached(javaBin, {"-jar", path}, workDir);
    } else if (path.endsWith(".exe", Qt::CaseInsensitive)) {
        QProcess::startDetached(path, {}, QString());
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
    double sens = readMinecraftSensitivity();
    if (sens < 0.0) return;

    QString dirPath = instanceToolsDir();
    QString cfgPath = QDir(dirPath).filePath("ninjabrainbot.json");
    QFile f(cfgPath);
    QJsonObject obj;
    if (f.open(QIODevice::ReadOnly)) {
        obj = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
    }
    obj["sensitivity"] = sens;
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(obj).toJson());
        f.close();
    }
}


