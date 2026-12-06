#pragma once

#include "app_context.h"

#include <QMainWindow>

class EditorPage;
class LeaguePage;
class MatchPage;
class PersonalPage;
class SeasonPage;
class QLabel;
class QListWidget;
class QProgressBar;
class QStackedWidget;
class QPushButton;

// 主窗口：左侧模式导航，右侧对应页面，底部状态栏显示任务进度。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString& dataDirectory, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* buildSidePanel();
    QWidget* buildErrorPage();
    void loadData(const QString& directory);
    void chooseDataDirectory();
    void refreshDataInfo();
    void showPage(int index);

    AppContext context_;
    QListWidget* nav_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QLabel* dataInfo_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* reloadButton_ = nullptr;
    QPushButton* chooseButton_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QLabel* errorLabel_ = nullptr;

    MatchPage* matchPage_ = nullptr;
    SeasonPage* seasonPage_ = nullptr;
    LeaguePage* leaguePage_ = nullptr;
    PersonalPage* personalPage_ = nullptr;
    EditorPage* editorPage_ = nullptr;
    int errorPageIndex_ = 0;
    QString dataDirectory_;
};
