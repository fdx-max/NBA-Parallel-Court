#pragma once

#include "app_context.h"
#include "game_api.h"
#include "ui_common.h"

#include <QWidget>

#include <vector>

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;

// 单场比赛：选两支球队、各配一套攻防战术、模拟比赛并查看比分与球员统计。
class MatchPage : public QWidget
{
    Q_OBJECT

public:
    explicit MatchPage(AppContext& context, QWidget* parent = nullptr);

    // 数据重新加载或球员被编辑后调用，重建球队下拉框和阵容表。
    void reloadFromData();
    void setBusy(bool busy);

private:
    // 一侧的选队、战术和阵容表。
    struct TeamPanel
    {
        QComboBox* team = nullptr;
        QComboBox* offense = nullptr;
        QComboBox* defense = nullptr;
        QTableWidget* roster = nullptr;
        int teamId() const;
        Tactics tactics() const;
    };

    // 赛后展示用的快照，模拟期间界面不直接读取引擎对象。
    struct ResultPlayer
    {
        int id = 0;
        QString name;
        QString position;
        bool starter = false;
    };

    struct MatchSnapshot
    {
        int homeId = 0;
        int awayId = 0;
        QString homeName;
        QString awayName;
        Tactics homeTactics{};
        Tactics awayTactics{};
        int rounds = 0;
        unsigned int seed = 0;
        nba::MatchResult result;
        std::vector<ResultPlayer> homePlayers;
        std::vector<ResultPlayer> awayPlayers;
        QString log;
    };

    QWidget* buildSetupCard();
    QWidget* buildDetailsCard();

    void populateTeamCombo(QComboBox* combo, int preferredId);
    void refreshRoster(TeamPanel& panel, int tabIndex, const QString& sideLabel);
    void refreshValidation();
    void clearResult();
    void showResult();

    void startMatch(bool useNewSeed);
    void swapTeams();
    void fillBoxScore(QTableWidget* table, const std::vector<nba::PlayerGameStats>& players,
                      const std::vector<ResultPlayer>& info);
    std::vector<ResultPlayer> snapshotRoster(int teamId) const;

    AppContext& context_;
    TeamPanel home_;
    TeamPanel away_;
    QSpinBox* roundsSpin_ = nullptr;
    QSpinBox* seedSpin_ = nullptr;
    QPushButton* startButton_ = nullptr;
    QPushButton* rematchButton_ = nullptr;
    QPushButton* swapButton_ = nullptr;
    QPushButton* clearButton_ = nullptr;
    QLabel* warningLabel_ = nullptr;

    ui::ScoreBoard* scoreBoard_ = nullptr;
    QTabWidget* detailsTabs_ = nullptr;
    QTableWidget* homeBox_ = nullptr;
    QTableWidget* awayBox_ = nullptr;
    QPlainTextEdit* logView_ = nullptr;
    QLabel* resultNote_ = nullptr;

    bool hasResult_ = false;
    MatchSnapshot last_;
};
