#pragma once

// 能力按每 36 分钟比较球员。这里读的是赛季原始计数，-1 表示该项目没有历史记录。
struct AbilitySeason
{
    int games;
    int orb;
    int drb;
    int ast;
    int stl;
    int blk;
    int tov;
};

// 一项能力保留当前分数和初始基准，比赛只把两者的差值应用到历史数据。
struct AbilityRating
{
    int rating;       // 当前能力值，供比赛读取。
    int anchorRating; // 历史赛季算出的原始能力值，作为修改能力时的比较基准。

    int Change() const { return rating - anchorRating; }
};

// 每 36 分钟的事件次数，是抽取出手者、篮板手等角色时用到的基础权重。
struct EventRates
{
    // fga、fta 是运动战与罚球出手，ast 是助攻，orb、drb 是前后场篮板，stl、blk、tov 是抢断、盖帽与失误。
    double fga = 14.0;
    double fta = 3.5;
    double ast = 3.0;
    double orb = 1.0;
    double drb = 4.0;
    double stl = 1.15;
    double blk = 0.5;
    double tov = 2.2;
};

// 两分、三分和罚球在原来的 ShootingProfile 中保存。这里存其他 13 项能力。
struct AbilityProfile
{
    int position; // PG 到 C 编号 0 到 4，供抽防守对位时比较位置距离。
    // 进攻四项分别控制创造出手、控球、传球和造犯规。
    AbilityRating creation;
    AbilityRating handle;
    AbilityRating pass;
    AbilityRating draw;
    // 防守相关档案包括前后场篮板、外线与内线防守、抢断和盖帽。
    AbilityRating oreb;
    AbilityRating dreb;
    AbilityRating perimeter;
    AbilityRating interior;
    AbilityRating steal;
    AbilityRating block;
    // 身体能力记录速度、力量和体能，部分回合权重还会考虑这些能力的变化。
    AbilityRating speed;
    AbilityRating strength;
    AbilityRating stamina;
    // 按历史赛季或默认值记录基准事件权重，由 EffectiveRates 应用能力变化。
    EventRates baseRates;
};

struct ShootingSeason;
// 用投篮档案和赛季细项生成回合能力，数据缺失时用位置参考值补齐。
AbilityProfile MakeAbilityProfile(const ShootingSeason& shooting, const AbilitySeason& data);
// 从当前能力和基准能力的差值计算比赛实际使用的事件权重。
EventRates EffectiveRates(const AbilityProfile& ability);

// 概率用 0 到 1 表示。logOddsChange 是能力、防守或体能给出的对数胜算修正量。
double AdjustProbability(double probability, double logOddsChange);
