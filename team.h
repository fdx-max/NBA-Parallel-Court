#pragma once
#include <vector>
#include <string>
#include <random>
#include <optional>
#include <iostream>
#include "ability.h"
#include "tactics.h"

// ==================== 赛季数据模型 ====================

// seconds 是总上场秒数。fgm/fga 包含两分和三分，tpm/tpa 只统计三分。
struct ShootingSeason
{
    std::string position;
    int seconds;
    int fgm;
    int fga;
    int tpm;
    int tpa;
    int ftm;
    int fta;
    bool isAbaSeason = false;  // ABA 在 NBA 引入三分线之前已使用三分球。
};

// 单项投篮能力。基础命中率是 0 到 1 的小数，例如 0.444 表示 44.4%。
struct ShotAbility
{
    int rating;           // 当前能力值。调整这一项就能模拟能力变化。
    int anchorRating;     // 由选定赛季算出的原始能力值，作为比较基准。
    double anchorChance;  // 用该赛季的命中、出手样本算出的基准命中率。
};

// 赛季投篮档案同时记录三类命中能力和三分出手倾向，供回合引擎分别读取。
struct ShootingProfile
{
    ShotAbility two;
    ShotAbility three;
    ShotAbility ft;
    double threePointShare;  // 全部投篮中选择三分的比例，与投出后进不进分开算。
};

// 将历史赛季的出手与命中换算成投篮基准，season 为赛季结束年份。
ShootingProfile MakeShootingProfile(const ShootingSeason& data, int season);
// 按当前评分相对基准的变化修正命中率，返回 0 到 100 的百分数。
double ShootingHitChance(const ShotAbility& ability, double ratingEffect);

// ==================== 球员与球队 ====================

// 枚举顺序同时用作首发位置下标，控卫到中锋对应 0 到 4。
enum class PlayerPosition { PointGuard, ShootingGuard, SmallForward, PowerForward, Center };

class player
{
public:
    std::string name;
    // 选用的历史赛季结束年份。自建球员和随机新秀用 0。
    int season;
    // 空值表示这名球员尚未录入赛季投篮数据，比赛时使用原始默认概率。
    std::optional<ShootingProfile> shooting{};
    std::optional<AbilityProfile> abilities{};  // 先留空，完整赛季档案才启用这组回合能力。
    // 编辑器字段：位置、身体条件和八项能力，与档案中的评分保持同步。
    int id = 0;
    PlayerPosition position = PlayerPosition::SmallForward;
    // 身高以厘米计，体重以千克计。赛季没有身体数据时由位置预设提供。
    int height_cm = 201, weight_kg = 100;
    int close_shot = 75, mid_range_shot = 72, three_point_shot = 68, free_throw_shot = 75;
    int ball_handling = 70, perimeter_defense = 72, rebound_ability = 68, stamina = 78;
    // 这组函数把编辑器属性换成基础命中百分数；比赛仍会按战术、防守和体能修正。
    int GetCloseShotChance() const;
    int GetMidRangeChance() const;
    int GetThreePointChance() const;
    int GetFreeThrowChance() const;
    // 综合最强投篮项目和控球，供自建球员的创造出手能力换算。
    int GetShotCreationWeight() const;
    // 按投篮、其他技术和位置计算综合评分，供卡片展示与生涯规则使用。
    int GetOverallRating() const;
    int GetStarterSlot() const;
};

class team
{
public:
    std::string name;
    // 名单的前五项为首发，下标 5–9 的球员依次对应这五个位置的替补。
    std::vector<player> playerlist;
    Tactics tactics{};  // 本队使用的进攻和防守战术，默认是基准战术。
};

// ==================== 单场技术统计 ====================
class stats //数据
{
public:
    // 前三项分别记录两分、三分和罚球的命中次数，用于计算得分。
    int two_p = 0;
    int three_p = 0;
    int ft = 0;
    int turnover = 0;
    int rebound = 0;
    int assist = 0;
    // 前场和后场篮板分别记录，rebound 保存两者的合计。
    int front_rebound = 0;
    int back_rebound = 0;
    int steal = 0;
    // 实际登场才置为 true，用于区分未上场和上场但技术统计为零。
    bool playedInGame = false;
    int block = 0;
    double minutes = 0.0;   // 由在场轮次换算，供体能计算使用。
};

// ==================== 对外接口 ====================

void PrintTeam(const team& a);

// 按百分数概率掷一次，返回是否命中。
bool IsShotMade(double hitChance, std::mt19937& engine);

// 单场终场比分，顺序和 PlayGame 接收两队的顺序一致。
struct GameScore
{
    int firstPoints;
    int secondPoints;
};

// 统计数组需与双方的整队名单等长，函数开赛时清空数组再记入本场结果。
// output 为空时仍计算整场比赛和统计，只跳过比赛输出。
GameScore PlayGame(const team& firstTeam, std::vector<stats>& firstStats,
                   const team& secondTeam, std::vector<stats>& secondStats,
                   int rounds, std::mt19937& engine, std::ostream* output = &std::cout);
