#pragma once

#include "season.h"

// ==================== 跨赛季生涯状态 ====================
struct PlayerCareer
{
    // 当前年龄、个人退役考虑年龄，以及触发能力退役的最低综合评分。
    int age;
    int retirementAge;
    int minimumRating;
};

struct CareerState
{
    std::map<int, team> teams;
    std::map<int, PlayerCareer> players;  // 只存现役球员，按 ID 与球队名单对应。
    // 新秀按 nextPlayerId 分配唯一编号，seasonsPlayed 记录已结算的赛季数。
    int nextPlayerId = 1;
    int seasonsPlayed = 0;
};

// ==================== 季后赛结果 ====================
struct PlayoffSeries
{
    int round;
    // 球队 ID 用于查名字和阵容，高低种子由常规赛排名确定。
    int highSeedTeamId;
    int lowSeedTeamId;
    int highSeedWins = 0;
    int lowSeedWins = 0;
    // 某队先赢四场后填入胜者 ID，games 按实际开打顺序保存比分。
    int winnerTeamId = 0;
    std::vector<SeasonGame> games;
};

struct PlayoffResult
{
    int championTeamId = 0;
    // 按轮次和对阵顺序保存全部系列赛，供控制台与界面展示。
    std::vector<PlayoffSeries> series;
};

// ==================== 休赛期记录 ====================
struct PlayerSeasonChange
{
    int teamId;
    int playerId;
    std::string name;
    // 球员原来的历史赛季版本和参与这一季模拟时的年龄。
    int historicalSeason;
    int age;
    // 记录成长前后评分，另存年龄和赛季表现对成长的影响。
    int ratingBefore;
    int ratingAfter;
    int ageEffect;
    int performanceEffect;
    int injuryLevel;  // 0 无伤、1 轻伤、2 中伤、3 重伤。
    // 年龄和能力是两个独立的退役条件，允许同一球员同时触发。
    bool ageRetirement;
    bool abilityRetirement;
    int rookieId;  // 0 表示没有发生阵容替补。
};

// 同一赛季的常规赛、季后赛与休赛期结果，以模拟赛季序号区分。
struct CareerSeasonResult
{
    int year;
    SeasonResult regularSeason;
    PlayoffResult playoffs;
    std::vector<PlayerSeasonChange> offseason;
};

// 复制初始阵容，生成当前球员的年龄和退役条件，分配下一名新秀的编号。
CareerState MakeCareer(const std::map<int, team>& teams, const std::map<int, player>& playerCatalog,
                       std::mt19937& engine);
// 根据常规赛排名排出种子，每轮采用七场四胜制。
PlayoffResult SimulatePlayoffs(const SeasonResult& regularSeason, const std::map<int, team>& teams,
                               int rounds, std::mt19937& engine);

// showGameScores 为 true 时，在每个系列赛的结果下打印逐场比分。
void PrintPlayoffResult(const PlayoffResult& result, const std::map<int, team>& teams,
                        std::ostream& output, bool showGameScores);
// controlledPlayerId 对应的球员由个人生涯决定退役，其他球员继续自动结算。
CareerSeasonResult SimulateCareerSeason(CareerState& career, int rounds, std::mt19937& engine,
                                        int controlledPlayerId = 0);
// 按阵容位置生成随机新秀，建立可直接交给比赛引擎的能力档案。
player MakeCareerRookie(int id, int slot, std::mt19937& engine);
// 把生涯能力的增减同步到比赛引擎，沿用球员已有的投篮与回合基准。
void ApplyCareerRatingChanges(player& athlete, const player& before);
// 按赛季输出战绩榜、季后赛结果和休赛期变化。
void PrintCareerSeason(const CareerSeasonResult& result, const CareerState& career, std::ostream& output);
