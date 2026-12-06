#pragma once

#include "career.h"
#include "tactics.h"
#include "team.h"

#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QWidget>

#include <map>
#include <vector>

class QLabel;
class QApplication;

namespace ui
{
// ==================== 主题 ====================
// 深色与浅色两套配色：默认跟随系统的深浅色设置，系统设置变化时运行中同步换肤。
bool systemPrefersDark();
void applyTheme(QApplication& app, bool dark);
void installSystemThemeWatcher(QApplication& app);

// ==================== 表格工具 ====================
// 带数值排序键的单元格：显示文字固定，排序按数值比较。
class SortableItem : public QTableWidgetItem
{
public:
    SortableItem(const QString& text, double sortValue) : QTableWidgetItem(text)
    {
        setData(Qt::UserRole, sortValue);
        setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    }
    bool operator<(const QTableWidgetItem& other) const override
    {
        return data(Qt::UserRole).toDouble() < other.data(Qt::UserRole).toDouble();
    }
};

void configureTable(QTableWidget* table, const QStringList& headers);
// 列很多的表格：字号降一号、表头内边距收窄，其余列按内容定宽，指定列吸收剩余宽度。
void configureCompactTable(QTableWidget* table, int stretchColumn);
// 表头对齐方式跟随首行单元格：数值列右对齐时表头也右对齐，避免表头和数字错位。
void syncHeaderAlignment(QTableWidget* table);
QTableWidgetItem* textItem(const QString& text);
QTableWidgetItem* centerItem(const QString& text);
QTableWidgetItem* numberItem(double value, int decimals = 0);
void clearTable(QTableWidget* table);

// ==================== 文本与枚举 ====================
QString positionShort(PlayerPosition position);
QString positionLabel(PlayerPosition position);
QString offenseName(OffenseTactic tactic);
QString defenseName(DefenseTactic tactic);
// 战术说明文字。引擎把说明放在 tactics.cpp 的匿名命名空间里，没有通过头文件导出，
// 这里按同一份数值表重写一份界面文案，只用在下拉框的悬停提示里，不占界面位置。
QString offenseDescription(OffenseTactic tactic);
QString defenseDescription(DefenseTactic tactic);
int pointsOf(const stats& box);
QString starterRole(std::size_t rosterIndex);

// ==================== 记分牌 ====================
class ScoreBoard : public QWidget
{
    Q_OBJECT

public:
    explicit ScoreBoard(QWidget* parent = nullptr);
    void setPreview(const QString& homeName, const QString& awayName);
    void setResult(const QString& homeName, int homePoints,
                   const QString& awayName, int awayPoints, const QString& note);

private:
    QLabel* homeName_ = nullptr;
    QLabel* homeScore_ = nullptr;
    QLabel* awayName_ = nullptr;
    QLabel* awayScore_ = nullptr;
    QLabel* note_ = nullptr;
    QLabel* phase_ = nullptr;
};

// ==================== 赛季结果表格 ====================
struct StandingRow
{
    int rank = 0;
    int teamId = 0;
    QString name;
    int wins = 0;
    int losses = 0;
    double winPercent = 0.0;
    double pointsPerGame = 0.0;
    double opponentPerGame = 0.0;
    double difference = 0.0;
    int totalFor = 0;
    int totalAgainst = 0;
};

struct PlayerRow
{
    int playerId = 0;
    QString name;
    QString team;
    QString position;
    int games = 0;
    double minutes = 0.0;
    double points = 0.0;
    double rebounds = 0.0;
    double assists = 0.0;
    double steals = 0.0;
    double blocks = 0.0;
    double turnovers = 0.0;
};

// 球队名称、球员所属球队和位置三张对照表，赛季结果展示时用来补全文字。
struct RosterMaps
{
    std::map<int, QString> teamNames;
    std::map<int, QString> playerTeams;
    std::map<int, QString> playerPositions;
    std::map<int, QString> playerNames;
};

RosterMaps buildRosterMaps(const std::map<int, team>& teams);
// 生涯赛季里退役球员已经离开阵容，改用休赛期记录补全当季名单。
void fillMapsFromOffseason(const std::vector<PlayerSeasonChange>& changes, RosterMaps& maps);

std::vector<StandingRow> buildStandings(const SeasonResult& result, const RosterMaps& maps);
void fillStandingsTable(QTableWidget* table, const std::vector<StandingRow>& rows);

std::vector<PlayerRow> buildPlayerRows(const SeasonResult& result, const RosterMaps& maps);
void fillPlayerTable(QTableWidget* table, const std::vector<PlayerRow>& rows, const QString& teamFilter);

QString playoffRoundName(int round, int totalRounds);
void fillSeriesTable(QTableWidget* table, const PlayoffResult& playoffs, const RosterMaps& maps);
void fillSeriesGamesTable(QTableWidget* table, const PlayoffSeries& series, const RosterMaps& maps);

// 球员卡片里的八项能力，按固定顺序排列，方便各页面复用。
struct AbilityField
{
    const char* label;
    int player::* value;
};
const std::vector<AbilityField>& abilityFields();
}
