#pragma once

#include "app_context.h"
#include "ui_common.h"

#include <QWidget>

#include <memory>
#include <random>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QTableWidget;

// 联盟生涯：跨赛季推进同一份联盟状态，查看每季战绩、季后赛、冠军和休赛期变化。
class LeaguePage : public QWidget
{
    Q_OBJECT

public:
    explicit LeaguePage(AppContext& context, QWidget* parent = nullptr);

    void reloadFromData();
    void setBusy(bool busy);

private:
    // 生涯运行时状态只由工作线程修改，界面线程在任务结束后读取。
    struct CareerRuntime
    {
        CareerState career;
        std::mt19937 engine;
    };

    // 一个赛季的展示快照。
    struct SeasonView
    {
        int year = 0;
        CareerSeasonResult result;
        ui::RosterMaps maps;
        std::vector<ui::StandingRow> standings;
        std::vector<ui::PlayerRow> players;
    };

    QWidget* buildControlCard();
    QWidget* buildHistoryPanel();
    QWidget* buildTabs();

    void startCareer();
    void advanceSeasons(int count);
    void clearCareer();
    void appendViews(std::vector<CareerSeasonResult>&& results);
    void showSeason(int index);
    void refreshRosterCombo();
    void showCurrentRoster();
    void fillOffseasonTable();
    void refreshSummary();
    void refreshButtons();

    AppContext& context_;
    QSpinBox* roundsSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QSpinBox* countSpin_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* nextButton_ = nullptr;
    QPushButton* multiButton_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* championLabel_ = nullptr;

    QListWidget* historyList_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QTableWidget* standingsTable_ = nullptr;
    QTableWidget* playerTable_ = nullptr;
    QTableWidget* seriesTable_ = nullptr;
    QTableWidget* seriesGamesTable_ = nullptr;
    QCheckBox* offseasonFilter_ = nullptr;
    QTableWidget* offseasonTable_ = nullptr;
    QComboBox* rosterTeamCombo_ = nullptr;
    QTableWidget* rosterTable_ = nullptr;

    std::shared_ptr<CareerRuntime> runtime_;
    std::vector<SeasonView> history_;
    int shownIndex_ = -1;
};
