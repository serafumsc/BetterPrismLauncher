#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QJsonArray>
#include "Application.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/pages/BasePage.h"

class ToolsPage : public QWidget, public BasePage {
    Q_OBJECT
public:
    explicit ToolsPage(MinecraftInstance* inst, QWidget* parent = nullptr);
    ~ToolsPage() override = default;

    QString displayName() const override { return tr("Tools"); }
    QIcon icon() const override { return APPLICATION->getThemedIcon("settings"); }
    QString id() const override { return "tools"; }

private slots:
    void refreshCatalog();
    void downloadSelected();
    void launchSelected();
    void openToolsFolder();
    void removeSelected();

private:
    QString instanceToolsDir() const;
    void reloadInstalledList();
    double readMinecraftSensitivity() const;
    void syncSensitivityToNinjabrain();

    MinecraftInstance* m_inst = nullptr;
    QLabel* m_statusLabel = nullptr;
    QListWidget* m_catalogList = nullptr;
    QListWidget* m_installedList = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_launchBtn = nullptr;
    QPushButton* m_openFolderBtn = nullptr;
    QPushButton* m_removeBtn = nullptr;
    QCheckBox* m_autoSyncCheck = nullptr;
    QJsonArray m_catalogData;
};

