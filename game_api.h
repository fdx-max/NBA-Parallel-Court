#pragma once

#include "career.h"
#include "personal_career.h"
#include "player_editor.h"

#include <filesystem>

namespace nba
{
// ==================== 数据加载与模拟默认值 ====================
inline constexpr int defaultRounds = 115;

struct GameData
{
    // 球员表和球队表都按 ID 索引。球队名单内保存实际参赛的球员资料。
    std::map<int, player> players;
    std::map<int, team> teams;
};

// dataDirectory 指向球队、球员、阵容和历史档案四张 CSV 所在目录。
GameData LoadGameData(const std::filesystem::path& dataDirectory);

// ==================== 单场模拟 ====================
struct MatchRequest
{
    int homeTeamId;
    int awayTeamId;
    // 为双方分别指定本场战术。省略时两队都使用均衡进攻和常规防守。
    Tactics homeTactics{};
    Tactics awayTactics{};
    int rounds = defaultRounds;
};

// 技术统计和球员 ID 成对返回，可以按 ID 找名字和历史版本。
struct PlayerGameStats
{
    int playerId;
    stats boxScore;
};

struct MatchResult
{
    GameScore score;
    // 两边都保留阵容顺序和未上场的球员。score.firstPoints 对应主队。
    std::vector<PlayerGameStats> homePlayers;
    std::vector<PlayerGameStats> awayPlayers;
};

// 随机数引擎由调用方持有。界面默认省略 output 即可静默模拟。
MatchResult SimulateMatch(const GameData& data, const MatchRequest& request,
                          std::mt19937& random, std::ostream* output = nullptr);

// ==================== 球员编辑 ====================
// draft 可取自已有球员的副本，或用 MakeCustomPlayerDraft 取得新建预设。
// 以下操作更新内存中的球队和球员目录，返回修改后或新建的球员 ID。
int EditRosterPlayer(GameData& data, int teamId, int playerId, const player& draft);
int AddCustomPlayer(GameData& data, int teamId, const player& draft, bool starter);
}
