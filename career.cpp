#include "career.h"
#include "player_editor.h"
#include "score.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

// ---- 生涯规则：年龄、表现、伤病、退役 ----

namespace
{
int RandomInt(int low, int high, std::mt19937& engine)
{
    return std::uniform_int_distribution<int>(low, high)(engine);
}

PlayerCareer MakePlayerCareer(int age, std::mt19937& engine)
{
    // 每人的两道退役门槛只抽一次，避免同一个人每年反复重抽。
    return {age, RandomInt(36, 44, engine), RandomInt(48, 57, engine)};
}

// 按年龄区间给出每季的成长基础值。年轻球员容易成长，年龄较大时衰退加快。
int AgeEffect(int age)
{
    if (age <= 23) return 3;
    if (age <= 26) return 2;
    if (age <= 30) return 0;
    if (age <= 33) return -1;
    if (age <= 36) return -2;
    return -4;
}

int PerformanceEffect(const player& athlete, const SeasonStats& season)
{
    const stats& box = season.totals;
    if (box.minutes <= 0) return 0;
    // 按每 36 分钟评价效率，小样本降低权重。用当前能力估计表现基线。
    const double contribution = CalculatePoints(box.two_p, box.three_p, box.ft)
        + 1.15 * box.rebound + 1.5 * box.assist + 2.0 * (box.steal + box.block) - 1.4 * box.turnover;
    // 综合评分越高，表现基线越高。累计不足 750 分钟时，用可靠度缩小表现修正。
    const double expected = 28.0 + (athlete.GetOverallRating() - 70) * 0.45;
    const double reliability = std::min(1.0, box.minutes / 750.0);
    return static_cast<int>(std::lround(std::clamp((36.0 * contribution / box.minutes - expected) / 6.0,
                                                   -3.0, 3.0) * reliability));
}

int RollInjury(int age, double minutes, std::mt19937& engine)
{
    // 休赛期结算伤病后遗症。年龄和实际出场负荷越高，发生概率越高。
    if (minutes <= 0) return 0;
    const double chance = std::clamp(0.05 + 0.008 * std::max(0, age - 25) + minutes / 22000.0, 0.0, 0.35);
    if (!std::bernoulli_distribution(chance)(engine)) return 0;
    // 已发生伤病后再抽严重程度，轻伤、中伤和重伤的条件概率分别为 60%、30% 和 10%。
    const int severity = RandomInt(1, 100, engine);
    if (severity <= 60) return 1;
    if (severity <= 90) return 2;
    return 3;
}

void AdjustRating(int& rating, int change)
{
    rating = std::clamp(rating + change, 0, 99);
}

// 新秀能力在位置预设的基础上按天赋浮动，单项限制在 55 到 86。
void RollRookieRating(int& rating, int talent, std::mt19937& engine)
{
    rating = std::clamp(rating + talent + RandomInt(-4, 4, engine), 55, 86);
}

void UpdateCareerRatings(player& athlete, int baseChange, int injury, std::mt19937& engine)
{
    // 保留调整前的属性，稍后只把能力差值同步到比赛档案。
    const player before = athlete;
    // 伤病对防守、篮板和体能的影响大于投射：前五项扣一次，后三项扣双倍。
    AdjustRating(athlete.close_shot, baseChange + RandomInt(-1, 1, engine) - injury);
    AdjustRating(athlete.mid_range_shot, baseChange + RandomInt(-1, 1, engine) - injury);
    AdjustRating(athlete.three_point_shot, baseChange + RandomInt(-1, 1, engine) - injury);
    AdjustRating(athlete.free_throw_shot, baseChange + RandomInt(-1, 1, engine) - injury);
    AdjustRating(athlete.ball_handling, baseChange + RandomInt(-1, 1, engine) - injury);
    AdjustRating(athlete.perimeter_defense, baseChange + RandomInt(-1, 1, engine) - injury * 2);
    AdjustRating(athlete.rebound_ability, baseChange + RandomInt(-1, 1, engine) - injury * 2);
    AdjustRating(athlete.stamina, baseChange + RandomInt(-1, 1, engine) - injury * 2);

    ApplyCareerRatingChanges(athlete, before);
}

}

// 把球员属性的变化同步到比赛档案，沿用赛季成长的同一套计算。
void ApplyCareerRatingChanges(player& athlete, const player& before)
{
    // 同步比赛引擎使用的评分，保留原始基准命中率和事件权重。
    auto& shot = *athlete.shooting;
    AdjustRating(shot.two.rating, (athlete.close_shot + athlete.mid_range_shot) / 2
                                - (before.close_shot + before.mid_range_shot) / 2);
    AdjustRating(shot.three.rating, athlete.three_point_shot - before.three_point_shot);
    AdjustRating(shot.ft.rating, athlete.free_throw_shot - before.free_throw_shot);

    // 将编辑器里的四类能力变化分摊给实际回合评分。例如控球变化同时影响创造出手、控球、传球和造犯规。
    auto& ability = *athlete.abilities;
    const int handling = athlete.ball_handling - before.ball_handling;
    const int defense = athlete.perimeter_defense - before.perimeter_defense;
    const int rebounding = athlete.rebound_ability - before.rebound_ability;
    const int stamina = athlete.stamina - before.stamina;
    AdjustRating(ability.creation.rating, handling);
    AdjustRating(ability.handle.rating, handling);
    AdjustRating(ability.pass.rating, handling);
    AdjustRating(ability.draw.rating, handling);
    AdjustRating(ability.oreb.rating, rebounding);
    AdjustRating(ability.dreb.rating, rebounding);
    AdjustRating(ability.perimeter.rating, defense);
    AdjustRating(ability.interior.rating, rebounding);
    AdjustRating(ability.steal.rating, defense);
    AdjustRating(ability.block.rating, rebounding);
    AdjustRating(ability.speed.rating, stamina);
    AdjustRating(ability.strength.rating, rebounding);
    AdjustRating(ability.stamina.rating, stamina);
}

// 退休补位和个人生涯共用新秀生成方法。
player MakeCareerRookie(int id, int slot, std::mt19937& engine)
{
    player rookie{};
    rookie.id = id;
    rookie.name = "Rookie #" + std::to_string(id);
    PreparePlayerForEditor(rookie, slot % 5);
    // talent 影响该新秀各项能力，再给每项单独加入小幅随机差异。
    const int talent = RandomInt(-13, 3, engine);
    RollRookieRating(rookie.close_shot, talent, engine);
    RollRookieRating(rookie.mid_range_shot, talent, engine);
    RollRookieRating(rookie.three_point_shot, talent, engine);
    RollRookieRating(rookie.free_throw_shot, talent, engine);
    RollRookieRating(rookie.ball_handling, talent, engine);
    RollRookieRating(rookie.perimeter_defense, talent, engine);
    RollRookieRating(rookie.rebound_ability, talent, engine);
    RollRookieRating(rookie.stamina, talent, engine);
    UpdateGameProfile(rookie, rookie, true);
    return rookie;
}

// ---- 生涯初始化 ----

CareerState MakeCareer(const std::map<int, team>& teams, const std::map<int, player>& playerCatalog,
                       std::mt19937& engine)
{
    CareerState career;
    // 用初始阵容的副本开新生涯，之后的年龄成长和补位在这份阵容上进行。
    career.teams = teams;
    // 从已有目录的下一个 ID 开始，并在遍历实际阵容时避开其中占用的编号。
    if (!playerCatalog.empty()) career.nextPlayerId = playerCatalog.rbegin()->first + 1;
    for (auto& [id, club] : career.teams)
    {
        for (player& athlete : club.playerlist)
        {
            career.nextPlayerId = std::max(career.nextPlayerId, athlete.id + 1);
            if (athlete.id <= 0 || career.players.count(athlete.id) != 0)
            {
                throw std::invalid_argument("Career players need unique positive IDs.");
            }
            // 直接传入的球队也可能缺少档案，先补齐，供赛季结束后的能力结算使用。
            if (!athlete.shooting || !athlete.abilities)
            {
                UpdateGameProfile(athlete, athlete, true);
            }
            // CSV 的年份是历史版本。初始年龄单独生成，版本年份保留。
            const int age = RandomInt(22, 34, engine);
            career.players.emplace(athlete.id, MakePlayerCareer(age, engine));
        }
    }
    return career;
}

// ==================== 季后赛对阵与晋级 ====================

namespace
{
// 种子编号从 1 开始。相邻两个种子打一组，胜者沿原对阵表晋级。
// 1 号和 2 号种子在两边，只有都打到决赛才会相遇。
constexpr std::size_t firstRoundSeeds[] = {
    1, 16, 8, 9, 4, 13, 5, 12,
    2, 15, 7, 10, 3, 14, 6, 11,
};

std::vector<std::size_t> MakeFirstRoundBracket(std::size_t teamCount)
{
    // 30 支队伍取前 16 名。小型联赛取能填满一张对阵表的 2、4 或 8 支队伍。
    std::size_t qualifiedCount = 2;
    while (qualifiedCount < 16 && qualifiedCount * 2 <= teamCount)
    {
        qualifiedCount *= 2;
    }

    std::vector<std::size_t> bracket;
    for (std::size_t seed : firstRoundSeeds)
    {
        if (seed <= qualifiedCount)
        {
            bracket.push_back(seed - 1);  // 转为从 0 开始的常规赛排名下标。
        }
    }
    return bracket;
}

// 七场四胜的主场安排。高种子在第 1、2、5、7 场主场。
constexpr bool highSeedAtHome[] = {true, true, false, false, true, false, true};

// 模拟一轮系列赛，保留实际打完的场次和首个赢四场的球队。
void PlayBestOfSeven(PlayoffSeries& series, const std::map<int, team>& teams,
                     int rounds, std::mt19937& engine)
{
    for (bool highAtHome : highSeedAtHome)
    {
        int homeId;
        int awayId;
        if (highAtHome)
        {
            homeId = series.highSeedTeamId;
            awayId = series.lowSeedTeamId;
        }
        else
        {
            homeId = series.lowSeedTeamId;
            awayId = series.highSeedTeamId;
        }

        // 单场使用常规赛同一个回合引擎。本轮系列赛只累计胜场和比分。
        const team& home = teams.at(homeId);
        const team& away = teams.at(awayId);
        std::vector<stats> homeStats(home.playerlist.size());
        std::vector<stats> awayStats(away.playerlist.size());
        const GameScore score = PlayGame(home, homeStats, away, awayStats, rounds, engine, nullptr);
        series.games.push_back({homeId, awayId, score});  // 保存主客队和比分，供赛后打印。

        int winnerId = awayId;
        if (score.firstPoints > score.secondPoints)
        {
            winnerId = homeId;
        }

        if (winnerId == series.highSeedTeamId)
        {
            ++series.highSeedWins;
        }
        else
        {
            ++series.lowSeedWins;
        }

        // 一方先赢 4 场就晋级，后面的比赛不用再打。
        if (series.highSeedWins == 4 || series.lowSeedWins == 4)
        {
            series.winnerTeamId = winnerId;
            return;
        }
    }
}
}

PlayoffResult SimulatePlayoffs(const SeasonResult& regularSeason, const std::map<int, team>& teams,
                               int rounds, std::mt19937& engine)
{
    // 排名顺序和常规赛战绩榜相同，排名越靠前，种子越高。
    const std::vector<int> rankings = RankSeasonTeams(regularSeason);
    if (rankings.size() < 2)
    {
        throw std::invalid_argument("Playoffs need at least two teams.");
    }

    std::vector<std::size_t> bracket = MakeFirstRoundBracket(rankings.size());
    PlayoffResult result;
    for (int round = 1; bracket.size() > 1; ++round)
    {
        std::vector<std::size_t> winners;
        for (std::size_t i = 0; i < bracket.size(); i += 2)
        {
            // 同一组里，常规赛排名下标小的一方是高种子，享有主场优势。
            // 对阵表里保存的是排名下标，转回球队 ID 后才能查阵容并模拟比赛。
            const std::size_t highSeed = std::min(bracket[i], bracket[i + 1]);
            const std::size_t lowSeed = std::max(bracket[i], bracket[i + 1]);
            PlayoffSeries series{};
            series.round = round;
            series.highSeedTeamId = rankings[highSeed];
            series.lowSeedTeamId = rankings[lowSeed];
            PlayBestOfSeven(series, teams, rounds, engine);

            if (series.winnerTeamId == series.highSeedTeamId)
            {
                winners.push_back(highSeed);
            }
            else
            {
                winners.push_back(lowSeed);
            }
            result.series.push_back(std::move(series));
        }

        // 按本轮的对阵顺序保存胜者，下一轮继续两两配对。
        bracket = std::move(winners);
    }

    result.championTeamId = rankings[bracket.front()];
    return result;
}

// ---- 单赛季推进 ----

CareerSeasonResult SimulateCareerSeason(CareerState& career, int rounds, std::mt19937& engine,
                                        int controlledPlayerId)
{
    // 先用同一套当前阵容打完常规赛和季后赛，再统一计算休赛期变化。
    CareerSeasonResult result{};
    result.year = career.seasonsPlayed + 1;
    result.regularSeason = SimulateSeason(career.teams, rounds, engine);
    result.playoffs = SimulatePlayoffs(result.regularSeason, career.teams, rounds, engine);

    for (auto& [id, club] : career.teams)
    {
        for (std::size_t slot = 0; slot < club.playerlist.size(); ++slot)
        {
            player& athlete = club.playerlist[slot];
            auto& status = career.players.at(athlete.id);
            const auto& season = result.regularSeason.playerStats.at(athlete.id);
            PlayerSeasonChange change{};
            change.teamId = id;
            change.playerId = athlete.id;
            change.name = athlete.name;
            change.historicalSeason = athlete.season;
            change.age = status.age;
            // 记录变化前的评分和年龄，再合成年龄、表现及伤病对本季成长的影响。
            change.ratingBefore = athlete.GetOverallRating();
            change.ageEffect = AgeEffect(status.age);
            change.performanceEffect = PerformanceEffect(athlete, season);
            change.injuryLevel = RollInjury(status.age, season.totals.minutes, engine);
            UpdateCareerRatings(athlete, change.ageEffect + change.performanceEffect, change.injuryLevel, engine);
            change.ratingAfter = athlete.GetOverallRating();
            change.ageRetirement = status.age >= status.retirementAge;
            change.abilityRetirement = change.ratingAfter < status.minimumRating;

            // 个人生涯的退役由休赛期决定。其他球员照常自动退役和补位。
            const bool computerPlayer = athlete.id != controlledPlayerId;
            if (computerPlayer && (change.ageRetirement || change.abilityRetirement))
            {
                // 老球员退出活跃名单，新秀继承这个阵容位置，同时使用新的独立球员 ID。
                career.players.erase(athlete.id);
                change.rookieId = career.nextPlayerId++;
                athlete = MakeCareerRookie(change.rookieId, static_cast<int>(slot), engine);
                const int rookieAge = RandomInt(19, 23, engine);
                career.players.emplace(athlete.id, MakePlayerCareer(rookieAge, engine));
            }
            else
            {
                ++status.age;
            }
            result.offseason.push_back(std::move(change));
        }
    }
    ++career.seasonsPlayed;
    return result;
}

// ==================== 季后赛结果输出 ====================

void PrintPlayoffResult(const PlayoffResult& result, const std::map<int, team>& teams,
                        std::ostream& output, bool showGameScores)
{
    output << "\n季后赛（七场四胜）\n";
    for (const PlayoffSeries& series : result.series)
    {
        output << "第 " << series.round << " 轮 | " << teams.at(series.highSeedTeamId).name
               << ' ' << series.highSeedWins << '-' << series.lowSeedWins << ' '
               << teams.at(series.lowSeedTeamId).name << " | 晋级 "
               << teams.at(series.winnerTeamId).name << '\n';

        // 系列赛比分按高、低种子输出，逐场比分按主、客队输出。
        if (showGameScores)
        {
            int gameNumber = 1;
            for (const SeasonGame& game : series.games)
            {
                output << "  第 " << gameNumber << " 场 | 主队 " << teams.at(game.homeTeamId).name
                       << ' ' << game.score.firstPoints << '-' << game.score.secondPoints
                       << " 客队 " << teams.at(game.awayTeamId).name << '\n';
                ++gameNumber;
            }
        }
    }
    output << "总冠军 " << teams.at(result.championTeamId).name << '\n';
}

// ==================== 生涯赛季结果输出 ====================

// 把赛季结果转成控制台文字。本季球员数据和下一季阵容可以不同。
void PrintCareerSeason(const CareerSeasonResult& result, const CareerState& career, std::ostream& output)
{
    output << "\n=== 第 " << result.year << " 赛季 ===\n";
    // 用当季快照查找球员，退役球员仍能出现在本季得分榜。
    std::map<int, player> playedPlayers;
    for (const auto& change : result.offseason)
    {
        player athlete{};
        athlete.name = change.name;
        athlete.season = change.historicalSeason;
        playedPlayers.emplace(change.playerId, std::move(athlete));
    }
    PrintSeasonResult(result.regularSeason, career.teams, playedPlayers, output);

    PrintPlayoffResult(result.playoffs, career.teams, output, false);

    int improved = 0, declined = 0, injured = 0, retired = 0;
    for (const auto& change : result.offseason)
    {
        improved += change.ratingAfter > change.ratingBefore;
        declined += change.ratingAfter < change.ratingBefore;
        injured += change.injuryLevel > 0;
        retired += change.rookieId != 0;
        if (change.rookieId == 0 && change.injuryLevel < 3) continue;
        output << change.name << " (" << change.age << " 岁) | 综合能力 " << change.ratingBefore
               << " -> " << change.ratingAfter;
        if (change.injuryLevel == 3) output << " | 重伤";
        if (change.ageRetirement) output << " | 达到退役年龄";
        if (change.abilityRetirement) output << " | 低于能力门槛";
        if (change.rookieId != 0) output << " | Rookie #" << change.rookieId << " 补位";
        output << '\n';
    }
    output << "休赛期汇总 | 进步 " << improved << " | 下滑 " << declined
           << " | 伤病 " << injured << " | 退役 " << retired << '\n';
}
