#include "season.h"
#include "score.h"  // 引入 CalculatePoints，用投篮命中和罚球命中次数换算得分。

#include <algorithm>  // 提供 std::stable_sort 排序和 std::min 取较小值。
#include <iomanip>  // 提供 std::setprecision，用来指定显示几位小数。
#include <stdexcept>  // 提供 std::invalid_argument，用来报告无效的球队数量。

// ==================== 赛季累计辅助 ====================

// 这个匿名命名空间里的辅助函数只供本文件使用。
namespace
{
// 把本队一场的得失分记入 record。
void RecordTeamGame(SeasonTeamStats& record, int points, int opponentPoints)
{
    if (points > opponentPoints)
    {
        ++record.wins;
    }
    else  // PlayGame 已通过加时处理平局，走到这里就是本队输。
    {
        ++record.losses;
    }
    record.pointsFor += points;
    record.pointsAgainst += opponentPoints;
}

// 将同一球员的一场统计加入整季累计，出场数用于计算场均。
void AddGameStats(SeasonStats& season, const stats& game)
{
    // 只有该场真的上过场，才增加出场次数。
    if (!game.playedInGame) return;

    ++season.gamesPlayed;
    season.totals.two_p += game.two_p;
    season.totals.three_p += game.three_p;
    season.totals.ft += game.ft;
    season.totals.front_rebound += game.front_rebound;  // 累加进攻篮板，也就是前场篮板。
    season.totals.back_rebound += game.back_rebound;  // 累加防守篮板，也就是后场篮板。
    season.totals.rebound += game.rebound;  // 累加篮板总数。game.rebound 已包含本场前后场篮板。
    season.totals.assist += game.assist;
    season.totals.block += game.block;
    season.totals.steal += game.steal;
    season.totals.turnover += game.turnover;
    season.totals.minutes += game.minutes;  // 累加上场分钟，PlayGame 已把加时的分钟算进本场统计。
}

void AddTeamGameStats(SeasonResult& result, const team& club, const std::vector<stats>& boxScore)
{
    for (std::size_t i = 0; i < boxScore.size(); ++i)
    {
        // 单场统计的下标与球队名单对应，赛季累计时改用球员 ID。
        // 用球员 ID 取赛季记录，首次遇到该 ID 时 [] 会创建一条初始记录。
        AddGameStats(result.playerStats[club.playerlist[i].id], boxScore[i]);
    }
}
}

// ==================== 常规赛模拟 ====================

// 从已载入的固定名单生成赛程，逐场模拟后返回结果。
SeasonResult SimulateSeason(const std::map<int, team>& teamCatalog,
                            // rounds 指每场常规时间轮数，engine 用引用传入，每打完一场会接着使用它的状态。
                            int rounds, std::mt19937& engine)
{
    if (teamCatalog.size() < 2)  // 至少要有两支队伍，才能排出一场主客队不同的比赛。
    {
        throw std::invalid_argument("A season needs at least two teams.");
    }

    SeasonResult result;
    // 预留 N × (N − 1) 场的容量，30 队时是 870 场。reserve 不会添加比赛。
    result.games.reserve(teamCatalog.size() * (teamCatalog.size() - 1));
    for (const auto& home : teamCatalog)
    {
        result.teamStats.try_emplace(home.first);  // 先为这支球队建立一条全零战绩，供比赛结束后累加。
        for (const auto& away : teamCatalog)
        {
            // 按主客队顺序配对，每对球队主客各打一场。
            if (home.first != away.first)
            {
                result.games.push_back({home.first, away.first});
            }
        }
    }

    for (SeasonGame& game : result.games)  // 用引用遍历赛程，循环里写入的比分会保存在对应的赛程记录上。
    {
        const team& homeTeam = teamCatalog.at(game.homeTeamId);
        const team& awayTeam = teamCatalog.at(game.awayTeamId);
        std::vector<stats> homeStats(homeTeam.playerlist.size());
        std::vector<stats> awayStats(awayTeam.playerlist.size());

        // 打完整场，将比分存入 game.score。最后的 nullptr 关闭比赛过程输出。
        game.score = PlayGame(homeTeam, homeStats, awayTeam, awayStats, rounds, engine, nullptr);
        // 以主队视角登记比分，firstPoints 是主队得分，secondPoints 是客队得分。
        RecordTeamGame(result.teamStats.at(game.homeTeamId), game.score.firstPoints, game.score.secondPoints);
        // 登记客队战绩时对调两边得分，让客队得分记到客队的 pointsFor。
        RecordTeamGame(result.teamStats.at(game.awayTeamId), game.score.secondPoints, game.score.firstPoints);
        AddTeamGameStats(result, homeTeam, homeStats);
        AddTeamGameStats(result, awayTeam, awayStats);
    }

    return result;
}

// ==================== 战绩排名 ====================

std::vector<int> RankSeasonTeams(const SeasonResult& result)
{
    std::vector<int> rankedTeams;  // 这个数组只存球队 ID，排序时只调整显示顺序。
    for (const auto& entry : result.teamStats)
    {
        rankedTeams.push_back(entry.first);
    }
    // 胜场相同时按赛季总净胜分排，再相同则保持球队 ID 顺序。
    // 稳定排序。比较函数返回 true 时，left 排在 right 前面。 [&] 让函数能引用 result。
    std::stable_sort(rankedTeams.begin(), rankedTeams.end(), [&](int left, int right)
    {
        const SeasonTeamStats& a = result.teamStats.at(left);
        const SeasonTeamStats& b = result.teamStats.at(right);
        if (a.wins != b.wins) return a.wins > b.wins;
        // 胜场相同再比较总净胜分，净胜分是总得分减总失分。
        return a.pointsFor - a.pointsAgainst > b.pointsFor - b.pointsAgainst;
    });
    return rankedTeams;
}

// ==================== 赛季结果输出 ====================

void PrintSeasonResult(const SeasonResult& result, const std::map<int, team>& teamCatalog,
                       const std::map<int, player>& playerCatalog, std::ostream& output)
{
    const auto rankedTeams = RankSeasonTeams(result);
    const auto flags = output.flags();  // 保存输出流当前的格式选项，函数结束前会恢复。
    const auto precision = output.precision();  // 保存原来的精度设置，因为下面要临时改成 1 位小数。
    output << std::fixed << std::setprecision(1);  // fixed 和 setprecision(1) 配合，让小数统一显示到小数点后一位。
    output << "\nRegular season complete: " << rankedTeams.size() << " teams, "
           << result.games.size() << " games\n";
    // 以下排名只使用常规赛累计战绩。季后赛可以直接复用球队 ID 的排名顺序。
    output << "\nTeam standings (points per game)\n";

    std::size_t rank = 1;
    for (int teamId : rankedTeams)
    {
        const SeasonTeamStats& record = result.teamStats.at(teamId);
        const double games = record.wins + record.losses;  // 胜场加负场就是总场次。用 double 便于接下来计算小数。
        output << rank++ << ". " << teamCatalog.at(teamId).name
               << " | W " << record.wins << " | L " << record.losses  // W 是胜场，L 是负场。
               << " | WIN% " << 100.0 * record.wins / games
               << " | PF " << record.pointsFor / games  // PF 是场均得分，等于赛季总得分除以总场次。
               << " | PA " << record.pointsAgainst / games  // PA 是场均失分，等于赛季总失分除以总场次。
               // DIFF 是场均净胜分，输出完毕后换行。
               << " | DIFF " << (record.pointsFor - record.pointsAgainst) / games << '\n';
    }

    // 球员得分榜每一项只需保存球员 ID 和排序用的场均得分。
    struct PlayerAverage
    {
        int playerId;
        double points;
    };
    std::vector<PlayerAverage> rankedPlayers;
    // 把 map 的每一项拆成 id 和 playerStats，结构化绑定。
    for (const auto& [id, playerStats] : result.playerStats)
    {
        if (playerStats.gamesPlayed == 0) continue;  // 跳过从未出场的球员，避免计算场均时除以 0。
        const stats& totals = playerStats.totals;
        const int points = CalculatePoints(totals.two_p, totals.three_p, totals.ft);
        // 把总得分转成 double 再除以出场次数，保存带小数的场均得分。
        rankedPlayers.push_back({id, static_cast<double>(points) / playerStats.gamesPlayed});
    }
    // 将球员列表按场均得分排序，同分保留原来的球员 ID 顺序。
    std::stable_sort(rankedPlayers.begin(), rankedPlayers.end(),
        [](const PlayerAverage& a, const PlayerAverage& b) { return a.points > b.points; });

    // 得分榜显示前十名，并按实际出场次数换算各项场均数据。
    constexpr std::size_t leaderboardSize = 10;
    output << "\nScoring leaders (top " << leaderboardSize << ", per game)\n";
    // 取榜单上限和实际球员数中的较小值，避免越过列表末尾。
    for (std::size_t i = 0; i < std::min(leaderboardSize, rankedPlayers.size()); ++i)
    {
        const PlayerAverage& average = rankedPlayers[i];
        const player& playerInfo = playerCatalog.at(average.playerId);
        // 按 ID 查球员整季的累计技术统计和出场数。
        const SeasonStats& seasonStats = result.playerStats.at(average.playerId);
        const stats& totals = seasonStats.totals;
        const double games = seasonStats.gamesPlayed;
        output << i + 1 << ". " << playerInfo.name;
        if (playerInfo.season > 0)  // 只有球员资料记录了有效版本年份，才显示年份。
        {
            output << " (" << playerInfo.season << ')';
        }
        // GP 是出场次数，MPG 是场均上场分钟。
        output << " | GP " << seasonStats.gamesPlayed << " | MPG " << totals.minutes / games
               << " | PTS " << average.points  // PTS 是场均得分，使用刚才参与排名时算好的值。
               // REB 是场均篮板，AST 是场均助攻。
               << " | REB " << totals.rebound / games << " | AST " << totals.assist / games
               // STL 是场均抢断，BLK 是场均盖帽。
               << " | STL " << totals.steal / games << " | BLK " << totals.block / games
               << " | TOV " << totals.turnover / games << '\n';  // TOV 是场均失误，输出完毕后换行。
    }

    output.flags(flags);  // 恢复调用时的输出格式，避免影响之后打印的内容。
    output.precision(precision);  // 恢复调用时的小数精度。
}
