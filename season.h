#pragma once  // 让编译器在同一个源文件的编译过程中只处理一次这个头文件。

#include "team.h"  // 取得比赛模块定义的 team、player、stats 和 GameScore 类型。

#include <iosfwd>  // 提供 std::ostream 的前置声明，供下面的输出函数声明使用。
#include <map>  // 提供 std::map，用 ID 查找球队或球员的赛季统计。
#include <random>  // 提供随机数引擎类型 std::mt19937。
#include <vector>  // 提供 std::vector，用来按顺序保存赛程。

// 赛程中的一场比赛，赛前记录双方，赛后再填比分。
struct SeasonGame
{
    int homeTeamId;  // 主队 ID，用它从球队目录里找到主队。
    int awayTeamId;  // 客队 ID，用它从球队目录里找到客队。
    GameScore score{};  // 双方最终得分，{} 让两队的初始分数为 0。
};

// 一支球队的赛季累计数据。
struct SeasonTeamStats
{
    int wins = 0;  // 球队赢了几场，开赛前为 0。
    int losses = 0;  // 球队输了几场，开赛前为 0。
    int pointsFor = 0;  // 球队整季一共得到的分数。
    int pointsAgainst = 0;  // 球队整季一共让对手得到的分数。
};

// 一名球员的赛季累计数据。
struct SeasonStats
{
    int gamesPlayed = 0;  // 球员实际登场的场次，用作计算场均的除数。
    stats totals{};  // 用单场 stats 的同一组字段累计整季数据，初始都为零或 false。
};

// 把赛程比分、球队战绩和球员统计一起交给调用方。
struct SeasonResult
{
    std::vector<SeasonGame> games;  // 按模拟顺序保存每场对阵及其最终比分。
    std::map<int, SeasonTeamStats> teamStats;  // 键是球队 ID，值是该队的胜负和总得失分。
    std::map<int, SeasonStats> playerStats;  // 键是球员 ID，值是该球员的出场次数和统计总量。
};

// 模拟整个常规赛并返回结果。teamCatalog 用 const 引用读取球队和名单。
SeasonResult SimulateSeason(const std::map<int, team>& teamCatalog,
                            int rounds, std::mt19937& engine);  // rounds 指每场常规时间的轮数，engine 由整季比赛共用。

// 返回排好序的球队 ID，常规赛战绩榜和季后赛种子共用这份排序。
std::vector<int> RankSeasonTeams(const SeasonResult& result);

// 读取赛季结果和球队目录，把战绩榜和球员榜写到指定输出。
void PrintSeasonResult(const SeasonResult& result, const std::map<int, team>& teamCatalog,
                       // playerCatalog 提供球员姓名和版本年份，output 可以是控制台等输出流。
                       const std::map<int, player>& playerCatalog, std::ostream& output);
