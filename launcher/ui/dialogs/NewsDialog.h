#pragma once

#include <QDialog>
#include <QHash>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QTabBar>

#include "news/NewsEntry.h"

namespace Ui {
class NewsDialog;
}

class NewsDialog : public QDialog {
    Q_OBJECT

   public:
    NewsDialog(QList<NewsEntryPtr> entries, QWidget* parent = nullptr);
    ~NewsDialog();

  public slots:
    void toggleArticleList();
    void selectSourceTab(int index); 
private slots:
    void selectedArticleChanged(const QString& new_title);
    void onSourceTabChanged(int index);
    void onUpdateClicked();

   private:
    void loadFeedForSource(int index);
    void populateEntries(const QList<NewsEntryPtr>& entries);

    Ui::NewsDialog* ui;
    QTabBar* m_sourceTabs = nullptr;
    QPushButton* m_githubBtn = nullptr;
    QPushButton* m_discordBtn = nullptr;
    QPushButton* m_wikiBtn = nullptr;
    QPushButton* m_updateBtn = nullptr;
    QNetworkAccessManager* m_nam = nullptr;

    QList<NewsEntryPtr> m_initialEntries;
    QHash<QString, NewsEntryPtr> m_entries;
    bool m_article_list_hidden = false;
};
