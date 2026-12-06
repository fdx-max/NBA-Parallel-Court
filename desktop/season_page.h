#pragma once

#include "app_context.h"
#include "ui_common.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QTableWidget;

// 常规赛：模拟整个赛季，查看战绩榜、球员统计、赛程比分，并可继续模拟季后赛。
class SeasonPage : public QWidget
{
    Q_OBJECT

public:
    explicit SeasonPage(AppContext& context, QWidget* parent = nullptr);

    void reloadFromData();
    void setBusy(bool busy);

private:
    QWidget* buildControlCard();
    QWidget* buildStandingsTab();
    QWidget* buildPlayerTab();
    QWidget* buildScheduleTab();
    QWidget* buildPlayoffTab();
    QWidget* buildTacticsTab();

    void simulateSeason();
    void simulatePlayoffs();
    void clearResults();
    void showSeason();
    void showPlayoffs();
    void fillSchedule();
    void fillPlayerTable();
    void refreshTeamFilters();
    void refreshTacticsTable();
    void refreshStatus();
    void showSelectedSeries();

    AppContext& context_;
    QSpinBox* roundsSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QPushButton* seasonButton_ = nullptr;
    QPushButton* playoffButton_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QTabWidget* tabs_ = nullptr;

    QTableWidget* standingsTable_ = nullptr;
    QComboBox* playerFilter_ = nullptr;
    QTableWidget* playerTable_ = nullptr;
    QComboBox* scheduleFilter_ = nullptr;
    QTableWidget* scheduleTable_ = nullptr;
    QLabel* championLabel_ = nullptr;
    QTableWidget* seriesTable_ = nullptr;
    QTableWidget* seriesGamesTable_ = nullptr;
    QTableWidget* tacticsTable_ = nullptr;
    QList<QComboBox*> tacticCombos_;

    bool hasSeason_ = false;
    bool hasPlayoffs_ = false;
    bool stale_ = false;
    SeasonResult season_;
    PlayoffResult playoffs_;
    ui::RosterMaps maps_;
    std::vector<ui::StandingRow> standings_;
    std::vector<ui::PlayerRow> playerRows_;
};
