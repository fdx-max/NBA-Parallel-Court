#include "team.h"
#include "score.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>

using namespace std;

// ---- 投篮档案换算 ----

ShootingProfile MakeShootingProfile(const ShootingSeason& data, int season)
{
    // 两分从总投篮里扣掉三分。给三类投篮分别加上预设的命中和出手，
    // 让出手很少的球员更接近默认命中水平，出手多的球员更接近自己的真实样本。
    const double p2 = (data.fgm - data.tpm + 150 * 0.54) / (data.fga - data.tpa + 150.0);
    const double p3 = (data.tpm + 120 * 0.36) / (data.tpa + 120.0);
    const double pft = (data.ftm + 60 * 0.78) / (data.fta + 60.0);

    // 每 36 分钟的出手数让不同上场时间的球员也能按同一口径比较。
    // 两分、三分能力都考虑出手量。log1p 会让出手量的额外加成逐渐变小。
    const double minutes = std::max(1.0, data.seconds / 60.0);
    const double fgaPer36 = data.fga / minutes * 36;
    const double tpaPer36 = data.tpa / minutes * 36;
    // 历史资料首次加载时，当前评分等于基准评分，之后的编辑或成长只改变当前能力。
    const auto makeAbility = [](double rawRating, double chance)
    {
        const int rating = static_cast<int>(std::round(std::clamp(rawRating, 25.0, 99.0)));
        return ShotAbility{rating, rating, chance};
    };

    // 位置只影响样本较少时的出手倾向，数值按各位置的历史出手习惯预设。
    double positionShare = 0.17;  // 没列到的是中锋
    if (data.position == "PG") positionShare = 0.46;
    else if (data.position == "SG") positionShare = 0.54;
    else if (data.position == "SF") positionShare = 0.45;
    else if (data.position == "PF") positionShare = 0.35;
    // season 保存赛季结束年份。1978–79 及更早的 NBA 赛季没有三分线，ABA 赛季有三分线。
    double threePointShare;
    if (season < 1980 && !data.isAbaSeason)
    {
        threePointShare = 0.0;
    }
    else
    {
        threePointShare = std::clamp((data.tpa + 40 * positionShare) / (data.fga + 40.0), 0.005, 0.98);
    }

    return {
        makeAbility(72 + 130 * (p2 - 0.52) + 6 * std::log1p(fgaPer36 / 8), p2),
        makeAbility(69 + 190 * (p3 - 0.34) + 8 * std::log1p(tpaPer36 / 3), p3),
        makeAbility(65 + 120 * (pft - 0.70), pft),
        threePointShare
    };
}

double ShootingHitChance(const ShotAbility& ability, double ratingEffect)
{
    // 能力差公式。先把概率换成对数胜算，再加上能力差，
    // 最后转回概率。这样同样的能力变化会按原来的命中水平调整，
    // 结果始终在 0% 到 100%。刚加载时，能力差为 0，结果就是基准命中率。
    const double ratingChange = (ability.rating - ability.anchorRating) * ratingEffect;
    return 100.0 * AdjustProbability(ability.anchorChance, ratingChange);
}

// ---- 展示与抽样 ----

void PrintTeam(const team& a)
{
    cout << a.name << "\n";
    for (int i = 0; i < a.playerlist.size(); i++)
    {
        cout << a.playerlist[i].name;
        if (a.playerlist[i].season != 0)
        {
            cout << " " << a.playerlist[i].season;
        }
        if (const auto& shooting = a.playerlist[i].shooting)
        {
            // 显示能力值方便核对赛季数据。这里的分数与回合的命中百分比是两回事。
            cout << " | 2P/3P/FT ability: " << shooting->two.rating << "/"
                << shooting->three.rating << "/" << shooting->ft.rating;
        }
        cout << '\n';
        if (const auto& ability = a.playerlist[i].abilities)
        {
            cout << "  Creation/Handle/Pass/Draw " << ability->creation.rating << "/" << ability->handle.rating
                << "/" << ability->pass.rating << "/" << ability->draw.rating
                << " | ORB/DRB " << ability->oreb.rating << "/" << ability->dreb.rating
                << " | Perimeter/Interior/STL/BLK " << ability->perimeter.rating << "/" << ability->interior.rating
                << "/" << ability->steal.rating << "/" << ability->block.rating
                << " | Speed/Strength/Stamina " << ability->speed.rating << "/" << ability->strength.rating
                << "/" << ability->stamina.rating << '\n';
        }
    }
}

bool IsShotMade(double hitChance, std::mt19937& engine)
{
    // 新的历史命中率可能有小数，例如 44.4%。传入百分数，抽样前再除以 100。
    std::bernoulli_distribution roll(std::clamp(hitChance, 0.0, 100.0) / 100.0);
    return roll(engine);
}

// ---- 回合引擎 ----

namespace
{
// 这些事件的统计和输出共用一份逻辑
// 用同一套得分规则合计全队球员的命中，常规时间与加时都从统计表取比分。
int CalculateTeamPoints(const std::vector<stats>& boxScore)
{
    int points = 0;
    for (const stats& playerStats : boxScore)
    {
        points += CalculatePoints(playerStats.two_p, playerStats.three_p, playerStats.ft);
    }
    return points;
}

bool PlayFreeThrows(const team& a, vector<stats>& v, size_t shooterIndex, int freeThrowAttempts,
                    std::mt19937& engine, std::ostream* output)
{
    const auto& shooting = a.playerlist[shooterIndex].shooting;
    // 没有赛季投篮档案的球员按默认 80% 罚球命中率处理。
    double freeThrowHitChance;
    if (shooting)
    {
        freeThrowHitChance = ShootingHitChance(shooting->ft, 0.032);
    }
    else
    {
        freeThrowHitChance = 80.0;
    }
    int madeFreeThrow = 0;
    bool made = false;
    for (int i = 0; i < freeThrowAttempts; i++)
    {
        made = IsShotMade(freeThrowHitChance, engine);
        if (made)
        {
            v[shooterIndex].ft++;
            madeFreeThrow++;
        }
    }
    if (output)
    {
        *output << a.name << " - " << a.playerlist[shooterIndex].name
            << " - free throws: " << madeFreeThrow << "/" << freeThrowAttempts
            << " (last " << (made ? "made" : "missed") << ")\n";
    }
    // 只返回最后一罚的结果，前面的罚失不会产生篮板。
    return made;
}

// 只有投进才记命中数，是否打印逐球文字由 output 决定。
void RecordShot(const team& a, vector<stats>& v, size_t shooterIndex, bool IsTwoPoint, bool made,
                std::ostream* output)
{
    if (made)
    {
        if (IsTwoPoint) v[shooterIndex].two_p++;
        else v[shooterIndex].three_p++;
    }
    if (output)
    {
        *output << a.name << " - " << a.playerlist[shooterIndex].name
            << " - " << (IsTwoPoint ? "2-point" : "3-point")
            << " - " << (made ? "made" : "missed") << '\n';
    }
}

// 先计篮板总数，再按前场或后场增加对应的小项。
void RecordRebound(const team& a, vector<stats>& v, size_t rebounder, bool front_rebound,
                   std::ostream* output)
{
    stats& playerStats = v[rebounder];
    playerStats.rebound++;
    if (front_rebound) playerStats.front_rebound++;
    else playerStats.back_rebound++;
    if (output)
    {
        *output << a.name << " - " << a.playerlist[rebounder].name
            << (front_rebound ? " - offensive rebound; possession continues" : " - defensive rebound") << '\n';
    }
}

// 每个元素都对应当前在场的一名球员。index 始终是整队名单下标，
// 所以即使一个位置换了人，事件也会记在实际球员的 v[index] 上。
struct OnCourtPlayer
{
    size_t index;
    const AbilityProfile* ability;
    EventRates rates;
    int Position() const { return ability ? ability->position : 2; }
};

// 从整队名单取当前上场者并计算事件权重。缺少能力档案时使用默认权重。
vector<OnCourtPlayer> MakeLineup(const team& a, const vector<size_t>& onCourt)
{
    vector<OnCourtPlayer> lineup;
    lineup.reserve(onCourt.size());
    for (size_t index : onCourt)
    {
        const auto& ability = a.playerlist[index].abilities;
        const AbilityProfile* abilityPtr = ability ? &*ability : nullptr;
        const EventRates rates = ability ? EffectiveRates(*ability) : EventRates{};
        lineup.push_back({index, abilityPtr, rates});
    }
    return lineup;
}

// 选择要取的球员数据，数值由 GetEventRate 从球员档案中读取。
enum class RateField
{
    FieldGoalAttempts,  // 运动战出手
    FreeThrowAttempts,  // 罚球出手
    Assists,            // 助攻
    OffensiveRebounds,  // 前场篮板
    DefensiveRebounds,  // 后场篮板
    Steals,             // 抢断
    Blocks,             // 盖帽
    Turnovers           // 失误
};

double GetEventRate(const EventRates& rates, RateField field)
{
    switch (field)
    {
    case RateField::FieldGoalAttempts:
        return rates.fga;
    case RateField::FreeThrowAttempts:
        return rates.fta;
    case RateField::Assists:
        return rates.ast;
    case RateField::OffensiveRebounds:
        return rates.orb;
    case RateField::DefensiveRebounds:
        return rates.drb;
    case RateField::Steals:
        return rates.stl;
    case RateField::Blocks:
        return rates.blk;
    case RateField::Turnovers:
        return rates.tov;
    }
    throw std::invalid_argument("Unknown event rate field.");
}

// 合计在场球员在某类事件上的权重。助攻计算可传入 exclude，排除投进球的球员。
double SumRate(const vector<OnCourtPlayer>& lineup, RateField field, const OnCourtPlayer* exclude = nullptr)
{
    double total = 0.0;
    for (const auto& p : lineup)
    {
        if (&p != exclude)
        {
            total += GetEventRate(p.rates, field);
        }
    }
    return total;
}

const OnCourtPlayer& PickPlayer(const vector<OnCourtPlayer>& lineup, RateField field, double power,
                               std::mt19937& engine, const OnCourtPlayer* exclude = nullptr,
                               double positionBias = 0.0)
{
    // 进入抽签的是每名在场球员的权重。助攻时把进球的人权重设为 0，
    // 篮板则另抽本队或对手的在场球员，可以抽到刚出手的人。
    // positionBias 是战术对出手位置的倾斜：正数偏向内线，负数偏向外线，0 不产生影响。
    vector<double> weights;
    weights.reserve(lineup.size());
    for (const auto& p : lineup)
    {
        if (&p == exclude)
        {
            weights.push_back(0.0);
        }
        else
        {
            const double eventWeight = std::pow(GetEventRate(p.rates, field), power);  // 由这项事件数据算出的基础权重。
            const double positionWeight = std::exp(positionBias * (p.Position() - 2));  // 战术带来的位置倍率。
            weights.push_back(eventWeight * positionWeight);
        }
    }
    std::discrete_distribution<size_t> choose(weights.begin(), weights.end());
    return lineup[choose(engine)];
}

// 按位置距离抽对位。与出手者的位置越接近，抽中概率越高。
const OnCourtPlayer& PickDefender(const vector<OnCourtPlayer>& defense, int position, std::mt19937& engine)
{
    vector<double> weights;
    weights.reserve(defense.size());
    for (const auto& p : defense)
    {
        weights.push_back(std::exp(-0.38 * std::abs(p.Position() - position)));
    }
    std::discrete_distribution<size_t> choose(weights.begin(), weights.end());
    return defense[choose(engine)];
}

// 2024–25 赛季的联盟场均参考值，作用是把场上合计换算成相对强度。
constexpr double leagueSteals = 6.105660510948575;
constexpr double leagueBlocks = 3.624098601152829;
constexpr double leagueOffensiveRebounds = 8.252987919955554;
constexpr double leagueDefensiveRebounds = 24.61517884724714;
constexpr double leaguePerimeter = 73.86888977287735;
constexpr double leagueInterior = 67.47860033503711;

// 先由个人投篮倾向决定基础的三分占比，再应用战术的三分权重倍率。
bool IsThreePoint(const player& shooter, std::mt19937& engine, double threePointWeight)
{
    const double threePointShare = shooter.shooting ? shooter.shooting->threePointShare : 0.40;
    if (threePointWeight == 1.0)
    {
        return IsShotMade(100.0 * threePointShare, engine);
    }

    // 只调整三分的权重，再与两分的原权重合计。三分占比为 0 的球员仍不会投三分。
    const double twoPointShare = 1.0 - threePointShare;
    const double adjustedThreeWeight = threePointShare * threePointWeight;
    const double adjustedThreeShare = adjustedThreeWeight / (twoPointShare + adjustedThreeWeight);
    return IsShotMade(100.0 * adjustedThreeShare, engine);
}

double ContestedHitChance(const player& shooter, const OnCourtPlayer& defender, bool three, double minutes,
                          double tacticEffect = 0.0)
{
    const auto& shooting = shooter.shooting;
    double base = three ? 0.36 : 0.52;
    if (shooting)
    {
        base = three ? shooting->three.anchorChance : shooting->two.anchorChance;
    }
    double attack = 0.0;
    if (shooting)
    {
        const ShotAbility& shot = three ? shooting->three : shooting->two;
        attack += 0.022 * (shot.rating - shot.anchorRating);
    }
    if (const auto& ability = shooter.abilities)
    {
        if (!three) attack += 0.003 * ability->strength.Change() + 0.002 * ability->speed.Change();
        // 现有程序按轮次推进，用已打过的在场轮次换算出分钟。体能越高，开始疲劳越晚。
        const double fatigue = std::max(0.0, minutes - (28.0 + (ability->stamina.rating - 50) * 0.2)) / 10.0;
        attack -= 0.06 * fatigue;
    }

    // 历史命中率已经包含被盖掉的出手。先去掉基准盖帽比例，
    // 再单独判一次盖帽，否则同一个盖帽影响会在命中率里算两遍。
    const double baselineBlock = three ? 0.014 : 0.085;
    // tacticEffect 是双方战术叠加后对这次投篮难易的修正，和进攻方的能力修正加在一起。
    const double unblockedChance = std::clamp(
        AdjustProbability(base, attack + tacticEffect) / (1.0 - baselineBlock), 0.05, 0.94);
    // 用对位防守人的内防或外防与联盟参考值比较，并叠加速度带来的干扰。
    double contest = 0.0;
    if (defender.ability)
    {
        if (three)
        {
            contest = -0.006 * (defender.ability->perimeter.rating - leaguePerimeter);
        }
        else
        {
            contest = -0.007 * (defender.ability->interior.rating - leagueInterior);
        }
        contest -= 0.0015 * defender.ability->speed.Change();
    }
    return 100.0 * std::clamp(AdjustProbability(unblockedChance, contest), 0.03, 0.96);
}

// 一方本回合需要的三样数据：整队名单、整队统计以及当前在场的球员。
struct OnCourtTeam
{
    const team& club;
    vector<stats>& boxScore;
    vector<OnCourtPlayer> lineup;
};

void RecordTurnover(const OnCourtTeam& offense, const OnCourtTeam& defense,
                    double stealChance, std::mt19937& engine, std::ostream* output)
{
    const size_t offender = PickPlayer(offense.lineup, RateField::Turnovers, 1.0, engine).index;
    offense.boxScore[offender].turnover++;
    if (output)
    {
        *output << offense.club.name << " - " << offense.club.playerlist[offender].name << " - turnover";
    }

    // 先记失误，再判断这次失误是否由对方抢断造成。
    if (IsShotMade(100.0 * stealChance, engine))
    {
        const size_t thief = PickPlayer(defense.lineup, RateField::Steals, 1.0, engine).index;
        defense.boxScore[thief].steal++;
        if (output)
        {
            *output << "; " << defense.club.name << " - " << defense.club.playerlist[thief].name << " - steal";
        }
    }
    if (output)
    {
        *output << '\n';
    }
}

void TryRecordAssist(const OnCourtTeam& offense, const OnCourtPlayer& shooter,
                     double assistMultiplier, std::mt19937& engine, std::ostream* output)
{
    if (offense.lineup.size() <= 1) return;

    // 只有进球者的队友才有机会拿到助攻。
    const double passing = SumRate(offense.lineup, RateField::Assists, &shooter);
    const double assistChance =
        std::clamp(0.635 * std::pow(passing / 14.5, 0.28) * assistMultiplier, 0.30, 0.88);
    if (!IsShotMade(100.0 * assistChance, engine)) return;

    const size_t passer = PickPlayer(offense.lineup, RateField::Assists, 1.45, engine, &shooter).index;
    offense.boxScore[passer].assist++;
    if (output)
    {
        *output << offense.club.name << " - " << offense.club.playerlist[passer].name << " - assist\n";
    }
}

bool PlayFieldGoal(const OnCourtTeam& offense, const OnCourtTeam& defense,
                   const OnCourtPlayer& shooter, bool three, const TacticEffect& tactic,
                   std::mt19937& engine, std::ostream* output)
{
    const auto& defender = PickDefender(defense.lineup, shooter.Position(), engine);
    double blockShotMultiplier;  // 两分和三分出手采用不同的盖帽倍率。
    if (three)
    {
        blockShotMultiplier = 0.25;
    }
    else
    {
        blockShotMultiplier = 1.55;
    }
    // 用在场五人的盖帽权重调整盖帽概率。两分和三分使用不同的倍率。
    const double blockChance = std::clamp(
        0.054 * blockShotMultiplier * SumRate(defense.lineup, RateField::Blocks) / leagueBlocks, 0.001, 0.24);

    // 先判断是否被盖帽。只有未被盖掉的投篮才判命中。
    bool made = false;
    if (IsShotMade(100.0 * blockChance, engine))
    {
        const size_t blocker = PickPlayer(defense.lineup, RateField::Blocks, 1.0, engine).index;
        defense.boxScore[blocker].block++;
        if (output)
        {
            *output << defense.club.name << " - " << defense.club.playerlist[blocker].name << " - block\n";
        }
    }
    else
    {
        const double shotModifier = three ? tactic.threePoint : tactic.twoPoint;
        const double hitChance = ContestedHitChance(offense.club.playerlist[shooter.index], defender,
                                                     three, offense.boxScore[shooter.index].minutes, shotModifier);
        made = IsShotMade(hitChance, engine);
    }

    RecordShot(offense.club, offense.boxScore, shooter.index, !three, made, output);
    if (made)
    {
        TryRecordAssist(offense, shooter, tactic.assist, engine, output);
    }
    return made;
}

// ==================== 单次进攻球权 ====================
void PlayPossession(const team& attackingTeam, vector<stats>& attackingStats, std::mt19937& engine,
                    const team& defendingTeam, vector<stats>& defendingStats,
                    const vector<size_t>& attackingLineup, const vector<size_t>& defendingLineup,
                    const TacticEffect& tactic, std::ostream* output)
{
    // 一开始就定位双方上场者和各自的整队统计，之后所有回合事件写回实际球员。
    const OnCourtTeam offense{attackingTeam, attackingStats, MakeLineup(attackingTeam, attackingLineup)};
    const OnCourtTeam defense{defendingTeam, defendingStats, MakeLineup(defendingTeam, defendingLineup)};

    const double fieldGoalRate = SumRate(offense.lineup, RateField::FieldGoalAttempts);
    const double freeThrowRate = SumRate(offense.lineup, RateField::FreeThrowAttempts);
    const double turnoverRate = SumRate(offense.lineup, RateField::Turnovers);
    // 用防守阵容的抢断权重估计施压强度。施压同时影响失误和失误后的抢断概率。
    const double pressure = std::clamp(SumRate(defense.lineup, RateField::Steals) / leagueSteals, 0.4, 2.5);
    const double turnoverChance = std::clamp(
        turnoverRate / (fieldGoalRate + 0.44 * freeThrowRate + turnoverRate) * (0.9 + 0.1 * pressure)
            * tactic.turnover,
        0.045, 0.25);
    const double stealChance = std::clamp(0.57 * std::pow(pressure, 0.25) * tactic.steal, 0.35, 0.77);
    // 罚球出手相对运动战出手越多，造到投篮犯规的概率越大，战术另作修正。
    const double foulChance =
        std::clamp(freeThrowRate / (2.15 * fieldGoalRate + freeThrowRate) * tactic.foul, 0.025, 0.23);
    // 前后场篮板各自与联盟基准比较，进攻方相对越强，越容易抢回球权。
    const double offensiveReboundStrength = SumRate(offense.lineup, RateField::OffensiveRebounds) / leagueOffensiveRebounds;
    const double defensiveReboundStrength = SumRate(defense.lineup, RateField::DefensiveRebounds) / leagueDefensiveRebounds;
    const double reboundStrength = offensiveReboundStrength / defensiveReboundStrength * tactic.rebound;

    // 每次循环处理失误、投篮或罚球。只有抢到前场篮板才进入下一次循环。
    while (true)
    {
        if (IsShotMade(100.0 * turnoverChance, engine))
        {
            RecordTurnover(offense, defense, stealChance, engine, output);
            return;
        }

        const bool fouled = IsShotMade(100.0 * foulChance, engine);
        // 发生投篮犯规时，按罚球数据选人，否则按运动战出手数据选人。
        RateField shooterRate = RateField::FieldGoalAttempts;
        if (fouled)
        {
            shooterRate = RateField::FreeThrowAttempts;
        }
        const OnCourtPlayer& shooter =
            PickPlayer(offense.lineup, shooterRate, tactic.shotPower, engine, nullptr, tactic.shotBias);
        const bool three = IsThreePoint(attackingTeam.playerlist[shooter.index], engine, tactic.threePointWeight);

        bool made;
        if (fouled)
        {
            // 被犯规时按两分或三分出手判两罚或三罚。最后一罚是否命中决定有没有篮板。
            const int freeThrowAttempts = three ? 3 : 2;
            made = PlayFreeThrows(attackingTeam, attackingStats, shooter.index, freeThrowAttempts, engine, output);
        }
        else
        {
            made = PlayFieldGoal(offense, defense, shooter, three, tactic, engine, output);
        }

        if (made) return;

        // 罚球最后一罚不中时，前场篮板的基准概率更低。
        // 抢到前场篮板就继续进攻，抢到后场篮板就结束这次球权。
        const double baseFrontChance = fouled ? 0.12 : 0.30;
        const double frontChance = std::clamp(baseFrontChance * std::pow(reboundStrength, 0.28), 0.06, 0.46);
        if (IsShotMade(100.0 * frontChance, engine))
        {
            const size_t rebounder = PickPlayer(offense.lineup, RateField::OffensiveRebounds, 1.08, engine).index;
            RecordRebound(attackingTeam, attackingStats, rebounder, true, output);
        }
        else
        {
            const size_t rebounder = PickPlayer(defense.lineup, RateField::DefensiveRebounds, 1.08, engine).index;
            RecordRebound(defendingTeam, defendingStats, rebounder, false, output);
            return;
        }
    }
}
}

// ---- 赛后输出 ----

void PlayResult(const team& club, const vector<stats>& clubStats, std::ostream& output)
{
    output << "\n" << club.name << " player points\n";
    // 把每名球员的命中数换算成得分，再累加成球队总分。
    int teamPoints = 0;
    for (size_t i = 0; i < club.playerlist.size(); i++)
    {
        const stats& playerStats = clubStats[i];
        int points = CalculatePoints(playerStats.two_p, playerStats.three_p, playerStats.ft);
        output << club.playerlist[i].name << ": " << points
            << " | AST " << playerStats.assist << " | REB " << playerStats.rebound
            << " (ORB " << playerStats.front_rebound << ", DRB " << playerStats.back_rebound << ")"
            << " | STL " << playerStats.steal << " | BLK " << playerStats.block << " | TOV " << playerStats.turnover
            << '\n';
        teamPoints += points;
    }
    output << "Team points: " << teamPoints << "\n";
}

// ---- 单场主流程 ----

GameScore PlayGame(const team& firstTeam, std::vector<stats>& firstStats, const team& secondTeam,
                   std::vector<stats>& secondStats, int rounds, std::mt19937& engine,
                   std::ostream* output)
{
    // 数字是整队名单中的下标。开场时名单里的前五人首发。
    vector<size_t> firstOnCourt = { 0, 1, 2, 3, 4 };
    vector<size_t> secondOnCourt = { 0, 1, 2, 3, 4 };

    if (rounds <= 0)
    {
        throw std::invalid_argument("A game needs at least one round.");
    }
    if (firstTeam.playerlist.size() < firstOnCourt.size() ||
        secondTeam.playerlist.size() < secondOnCourt.size() ||
        firstStats.size() != firstTeam.playerlist.size() ||
        secondStats.size() != secondTeam.playerlist.size())
    {
        throw std::invalid_argument("Each team needs at least five players and one stats entry per player.");
    }

    // 同一个统计数组可以多次使用。每次开赛先清空两队本场的所有技术统计。
    for (auto& playerStats : firstStats)
    {
        playerStats = stats{};
    }
    for (auto& playerStats : secondStats)
    {
        playerStats = stats{};
    }

    // 先把双方首发记为已经上场，替补真正换上后再做登场标记。
    for (auto& x : firstOnCourt)
    {
        firstStats[x].playedInGame = true;
    }
    for (auto& x : secondOnCourt)
    {
        secondStats[x].playedInGame = true;
    }

    // 下标对应场上位置。窗口单位是比赛分钟，换人发生在达到该分钟的第一轮开始时。
    const double minutesPerRound = 48.0 / rounds;
    const int restRounds = static_cast<int>(std::round(12.0 / minutesPerRound));  // 替补约打 12 分钟。
    const int earliestSubstitution[] = {22, 18, 11, 25, 9};
    const int latestSubstitution[] = {26, 20, 20, 25, 14};
    // 两个换人轮次表按场上位置存数据。例如 firstSubstitutionRounds[2] 是第一队第三个位置的换人轮次。
    vector<int> firstSubstitutionRounds(firstOnCourt.size());
    vector<int> secondSubstitutionRounds(secondOnCourt.size());
    for (size_t slot = 0; slot < firstOnCourt.size(); slot++)
    {
        // 第 1 轮开始时已经过 0 分钟，因此把抽到的分钟换算成轮次后要加 1。
        std::uniform_int_distribution<int> chooseSubstitutionRound(
            earliestSubstitution[slot], latestSubstitution[slot]);
        firstSubstitutionRounds[slot] = 1 + static_cast<int>(
            std::ceil(chooseSubstitutionRound(engine) * double(rounds) / 48.0));
        secondSubstitutionRounds[slot] = 1 + static_cast<int>(
            std::ceil(chooseSubstitutionRound(engine) * double(rounds) / 48.0));
    }

    // 本场攻防选择在赛前确定，每个方向的战术只需叠加一次。
    const TacticEffect firstAttack = CombineTactics(firstTeam.tactics.offense, secondTeam.tactics.defense);
    const TacticEffect secondAttack = CombineTactics(secondTeam.tactics.offense, firstTeam.tactics.defense);

    // 常规时间和加时使用同一套回合逻辑。每轮双方各进攻一次。
    const auto playRound = [&](double roundMinutes)
    {
        // 只给此刻的上场球员累加这一轮分钟。次数增加时，投篮引擎会据此计算疲劳。
        for (size_t index : firstOnCourt) firstStats[index].minutes += roundMinutes;
        for (size_t index : secondOnCourt) secondStats[index].minutes += roundMinutes;

        PlayPossession(firstTeam, firstStats, engine, secondTeam, secondStats,
                        firstOnCourt, secondOnCourt, firstAttack, output);
        PlayPossession(secondTeam, secondStats, engine, firstTeam, firstStats,
                        secondOnCourt, firstOnCourt, secondAttack, output);
    };

    for (int round = 1; round <= rounds; round++)
    {
        if (output)
        {
            *output << "\nRound " << round << '\n';
        }

        for (size_t slot = 0; slot < firstOnCourt.size(); slot++)
        {
            // 场上位置 0 到 4 分别对应整队名单里的替补 5 到 9。
            // slot 是场上位置，benchIndex 是准备换上场的球员在整队名单里的下标。
            const size_t benchIndex = firstOnCourt.size() + slot;
            // 休息期间用替补，休息结束后用原首发；名单中没有对应替补时继续用首发。
            size_t firstIndex = slot;
            if (benchIndex < firstTeam.playerlist.size() && round >= firstSubstitutionRounds[slot]
                && round - firstSubstitutionRounds[slot] < restRounds)
            {
                firstIndex = benchIndex;
            }
            if (firstOnCourt[slot] != firstIndex)
            {
                if (output)
                {
                    *output << firstTeam.name << " - substitution: "
                              << firstTeam.playerlist[firstOnCourt[slot]].name << " -> "
                              << firstTeam.playerlist[firstIndex].name << '\n';
                }
                // 只更新这个场上位置的人。换下球员的本场统计仍留在他原来的整队下标。
                firstOnCourt[slot] = firstIndex;
                firstStats[firstIndex].playedInGame = true;
            }
            size_t secondIndex = slot;
            if (benchIndex < secondTeam.playerlist.size() && round >= secondSubstitutionRounds[slot]
                && round - secondSubstitutionRounds[slot] < restRounds)
            {
                secondIndex = benchIndex;
            }
            if (secondOnCourt[slot] != secondIndex)
            {
                if (output)
                {
                    *output << secondTeam.name << " - substitution: "
                              << secondTeam.playerlist[secondOnCourt[slot]].name << " -> "
                              << secondTeam.playerlist[secondIndex].name << '\n';
                }
                // 第二队也更新自己的场上名单，其球员统计继续用 secondStats 的整队下标。
                secondOnCourt[slot] = secondIndex;
                secondStats[secondIndex].playedInGame = true;
            }
        }

        playRound(minutesPerRound);
    }

    GameScore score{CalculateTeamPoints(firstStats), CalculateTeamPoints(secondStats)};
    if (score.firstPoints == score.secondPoints)
    {
        // 加时沿用常规时间结束时的阵容，保留本场已有的比分和技术统计。
        const int overtimeRounds = std::max(1, static_cast<int>(std::lround(5.0 / minutesPerRound)));
        const double overtimeMinutesPerRound = 5.0 / overtimeRounds;
        // 一节加时折算为 5 分钟。若打完仍平局，就继续加时直到分出胜负。
        for (int overtime = 1; score.firstPoints == score.secondPoints; ++overtime)
        {
            if (output)
            {
                *output << "\nOvertime " << overtime << '\n';
            }
            for (int round = 0; round < overtimeRounds; ++round)
            {
                playRound(overtimeMinutesPerRound);
            }
            score = {CalculateTeamPoints(firstStats), CalculateTeamPoints(secondStats)};
        }
    }

    if (output)
    {
        PlayResult(firstTeam, firstStats, *output);
        PlayResult(secondTeam, secondStats, *output);
    }
    return score;
}
