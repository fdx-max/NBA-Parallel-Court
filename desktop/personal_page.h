#pragma once

#include "app_context.h"
#include "personal_career.h"
#include "ui_common.h"

#include <QWidget>

#include <memory>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QVBoxLayout;

// 个人生涯：创建新秀、签约、逐季模拟，并按引擎给出的生涯阶段处理训练、转队和退役。
class PersonalPage : public QWidget
{
    Q_OBJECT

public:
    explicit PersonalPage(AppContext& context, QWidget* parent = nullptr);

    void reloadFromData();
    void setBusy(bool busy);

private:
    // 一季的个人记录，赛季结束时立刻写入，之后的选择不会改动它。
    struct SeasonRow
    {
        int year = 0;
        int teamId = 0;
        QString teamName;
        int wins = 0;
        int losses = 0;
        int age = 0;
        int games = 0;
        int points = 0;
        double minutes = 0.0;
        double pointsPerGame = 0.0;
        int twoMade = 0;
        int threeMade = 0;
        int freeThrows = 0;
        int rebounds = 0;
        int assists = 0;
        int steals = 0;
        int blocks = 0;
        int turnovers = 0;
        int ratingBefore = 0;
        int ratingAfter = 0;
        int ageEffect = 0;
        int performanceEffect = 0;
        int injuryLevel = 0;
        QString championName;
        bool championIsMine = false;
    };

    QWidget* buildControlCard();
    QWidget* buildProfileCard();
    QWidget* buildTabs();

    void startCareer();
    // action 在工作线程执行，after 在界面线程、任务成功之后执行。
    void runAction(const QString& label, std::function<void()> action, std::function<void()> after = {});
    void recordSeason();
    void refresh();
    void rebuildActions();
    void clearActionArea();
    void fillProfile();
    void fillSeasonTab();
    void fillHistoryTable();
    void fillMyTeam();
    void appendLog(const QString& text);
    QString stageText() const;
    QString retirementText() const;

    AppContext& context_;
    QSpinBox* roundsSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;

    QLabel* nameLabel_ = nullptr;
    QLabel* metaLabel_ = nullptr;
    QLabel* overallLabel_ = nullptr;
    QLabel* abilityLabel_ = nullptr;
    QLabel* summaryLabel_ = nullptr;
    QLabel* stageLabel_ = nullptr;
    QWidget* actionArea_ = nullptr;
    QVBoxLayout* actionLayout_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;

    QTabWidget* tabs_ = nullptr;
    QLabel* seasonSummaryLabel_ = nullptr;
    QTableWidget* seasonStatsTable_ = nullptr;
    QTableWidget* historyTable_ = nullptr;
    QTableWidget* teamTable_ = nullptr;
    QTableWidget* standingsTable_ = nullptr;
    QTableWidget* seriesTable_ = nullptr;
    QTableWidget* seriesGamesTable_ = nullptr;

    std::unique_ptr<nba::PersonalCareerSession> session_;
    std::vector<SeasonRow> history_;
    bool hasLastSeason_ = false;
    CareerSeasonResult lastSeason_;
    ui::RosterMaps lastSeasonMaps_;
    std::vector<ui::StandingRow> lastStandings_;
    int lastSeasonTeamId_ = 0;
};
