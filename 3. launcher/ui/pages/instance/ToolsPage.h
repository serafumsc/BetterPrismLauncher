#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QJsonArray>
#include "minecraft/MinecraftInstance.h"
#include "ui/pages/BasePage.h"

class ToolsPage : public QWidget, public BasePage {
    Q_OBJECT

   public:
    explicit ToolsPage(MinecraftInstance* inst, QWidget* parent = nullptr);
    ~ToolsPage() override = default;

    QString displayName() const override { return tr("Tools"); }
    QIcon icon() const override { return QIcon::fromTheme("settings"); }
    QString id() const override { return "tools"; }
    QString helpPage() const override { return "Tools"; }

   private slots:
    void refreshCatalog();
    void downloadSelected();
    void launchSelected();
    void removeSelected();
    void syncSensitivityToNinjabrain();
    void openToolsFolder();

   private:
    QString instanceToolsDir() const;
    void reloadInstalledList();
    double readMinecraftSensitivity() const;

    MinecraftInstance* m_inst = nullptr;
    QListWidget* m_catalogList = nullptr;
    QListWidget* m_installedList = nullptr;
    QPushButton* m_downloadBtn = nullptr;
    QPushButton* m_launchBtn = nullptr;
    QPushButton* m_removeBtn = nullptr;
    QPushButton* m_syncBtn = nullptr;
    QCheckBox* m_autoSyncCheck = nullptr;
    QLabel* m_statusLabel = nullptr;
    QJsonArray m_catalogData;
};

