#include "game_api.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

// ==================== CSV 数据加载 ====================
namespace
{
using namespace std;


// 读取并校验第一行表头，返回已经跳过表头的文件流。
ifstream OpenCsv(const std::filesystem::path& directory, const char* fileName, const char* header)
{
    ifstream file(directory / fileName);
    string line;
    if (!getline(file, line))
    {
        throw runtime_error(string("Cannot read ") + fileName);
    }
    if (line != header)
    {
        throw runtime_error(string("Unexpected header in ") + fileName);
    }
    return file;
}

// 把一行按逗号拆开。expectedCount 是这个文件每一行应该有几列。
vector<string> ReadCsvFields(const string& line, size_t expectedCount, const char* fileName)
{
    istringstream row(line);
    vector<string> fields;
    string field;
    while (getline(row, field, ','))
    {
        if (field.empty())
        {
            throw runtime_error(string("Empty field in ") + fileName + ": " + line);
        }
        fields.push_back(field);
    }
    if (fields.size() != expectedCount || line.back() == ',')
    {
        throw runtime_error(string("Invalid row in ") + fileName + ": " + line);
    }
    return fields;
}

int ReadInteger(const string& text)
{
    // consumed 保存 stoi 读了几个字符，用来检查整个字段是否都被解析成数字。
    size_t consumed = 0;
    int value = stoi(text, &consumed);
    if (consumed != text.size())
    {
        throw runtime_error("Invalid integer: " + text);
    }
    return value;
}

void LoadShootingProfiles(const std::filesystem::path& directory, map<int, player>& playerCatalog)
{
    const char* fileName = "player_shooting.csv";
    // 正式名单必须配有历史档案。league 列用来区分 NBA 和 ABA 的投篮规则。
    const string abilityHeader =
        "player_id,season,position,seconds,fgm,fga,tpm,tpa,ftm,fta,games,orb,drb,ast,stl,blk,tov";
    ifstream file(directory / fileName);
    string header;
    if (!getline(file, header))
    {
        throw runtime_error(string("Cannot read ") + fileName);
    }
    // 旧表只有 17 列时沿用 NBA 规则。新版最后一列明确标出 NBA 或 ABA。
    const bool hasLeagueColumn = header == abilityHeader + ",league";
    if (!hasLeagueColumn && header != abilityHeader)
    {
        throw runtime_error(string("Unexpected header in ") + fileName);
    }
    std::size_t fieldCount = 17;
    if (hasLeagueColumn)
    {
        fieldCount = 18;
    }
    string line;
    while (getline(file, line))
    {
        const auto fields = ReadCsvFields(line, fieldCount, fileName);
        const int playerId = ReadInteger(fields[0]);
        const int season = ReadInteger(fields[1]);
        // 比赛引擎要据此判断历史球员能否出手三分。
        bool isAbaSeason = false;
        if (hasLeagueColumn)
        {
            if (fields[17] == "ABA")
            {
                isAbaSeason = true;
            }
            else if (fields[17] != "NBA")
            {
                throw runtime_error("Invalid league in player_shooting.csv: " + line);
            }
        }
        const ShootingSeason data{
            fields[2], ReadInteger(fields[3]), ReadInteger(fields[4]), ReadInteger(fields[5]),
            ReadInteger(fields[6]), ReadInteger(fields[7]), ReadInteger(fields[8]), ReadInteger(fields[9]),
            isAbaSeason
        };

        // 先检查样本，再计算概率。两分命中 = fgm - tpm，两分出手 = fga - tpa。
        // 总投篮必须包含三分，两分或三分的命中数都不能超过各自的出手数。
        const bool validPosition = data.position == "PG" || data.position == "SG" ||
            data.position == "SF" || data.position == "PF" || data.position == "C";
        if (season <= 0 || !validPosition || data.seconds <= 0 ||
            data.tpm < 0 || data.tpa < data.tpm || data.fgm < data.tpm || data.fga < data.tpa ||
            data.fgm - data.tpm > data.fga - data.tpa || data.ftm < 0 || data.fta < data.ftm ||
            (season < 1980 && !isAbaSeason && data.tpa != 0))
        {
            throw runtime_error("Invalid shooting data in player_shooting.csv: " + line);
        }

        // 用原来 players.csv 的 ID 找球员。每个 ID 只对应一个赛季版本，
        // 同名球员若要有两个版本，需要在球员库里分别登记两个 ID。
        const auto playerEntry = playerCatalog.find(playerId);
        if (playerEntry == playerCatalog.end() || playerEntry->second.shooting)
        {
            throw runtime_error("Unknown or duplicate player ID in player_shooting.csv: " + to_string(playerId));
        }
        player& playerData = playerEntry->second;
        playerData.season = season;
        playerData.shooting = MakeShootingProfile(data, season);
        const AbilitySeason history{
            ReadInteger(fields[10]), ReadInteger(fields[11]), ReadInteger(fields[12]),
            ReadInteger(fields[13]), ReadInteger(fields[14]), ReadInteger(fields[15]),
            ReadInteger(fields[16])
        };
        // 早期赛季可能缺少细项。-1 代表未知，0 代表有统计且确实为零。
        if (history.games <= 0 || history.orb < -1 || history.drb < -1 || history.ast < -1 ||
            history.stl < -1 || history.blk < -1 || history.tov < -1)
        {
            throw runtime_error("Invalid ability data in player_shooting.csv: " + line);
        }
        playerData.abilities = MakeAbilityProfile(data, history);
    }
}

map<int, player> LoadPlayers(const std::filesystem::path& directory)
{
    map<int, player> playerCatalog;  // 球员 ID 对应球员资料。
    string line;
    ifstream file = OpenCsv(directory, "players.csv", "id,name,score");
    while (getline(file, line))
    {
        const auto fields = ReadCsvFields(line, 3, "players.csv");
        const int playerId = ReadInteger(fields[0]);
        // 基础名单没有赛季列。之后若有历史记录，再按 ID 补上赛季和能力。
        // 第三列 score 是旧版遗留字段，比赛引擎不使用，读取后忽略。
        player playerData{};  // {} 把未读取的字段（如 season）置零。
        playerData.id = playerId;
        playerData.name = fields[1];
        if (!playerCatalog.emplace(playerId, std::move(playerData)).second)
        {
            throw runtime_error("Duplicate player ID: " + to_string(playerId));
        }
    }

    // 要在读 rosters.csv 之前执行，球队复制球员资料时才能一并拿到能力。
    LoadShootingProfiles(directory, playerCatalog);
    return playerCatalog;
}

// 先建立按球队 ID 索引的名单容器，球员稍后由 LoadRosters 按阵容表加入。
map<int, team> LoadTeams(const std::filesystem::path& directory)
{
    string line;
    map<int, team> teamCatalog;
    ifstream teamsFile = OpenCsv(directory, "teams.csv", "id,name");
    while (getline(teamsFile, line))
    {
        const auto fields = ReadCsvFields(line, 2, "teams.csv");
        const int teamId = ReadInteger(fields[0]);
        if (!teamCatalog.emplace(teamId, team(fields[1])).second)
        {
            throw runtime_error("Duplicate team ID: " + to_string(teamId));
        }
    }
    return teamCatalog;
}

// 按每一行的球队 ID 和球员 ID 关联两张基础表，顺序决定轮换位置。
void LoadRosters(const std::filesystem::path& directory, map<int, team>& teamCatalog,
                 const map<int, player>& playerCatalog)
{
    string line;
    ifstream rostersFile = OpenCsv(directory, "rosters.csv", "team_id,player_id");
    set<pair<int, int>> rosterEntries;  // 检查同一支队的名单是否重复登记同一个球员。
    while (getline(rostersFile, line))
    {
        const auto fields = ReadCsvFields(line, 2, "rosters.csv");
        const int teamId = ReadInteger(fields[0]);
        const int playerId = ReadInteger(fields[1]);
        const auto teamEntry = teamCatalog.find(teamId);
        const auto playerEntry = playerCatalog.find(playerId);
        if (teamEntry == teamCatalog.end() || playerEntry == playerCatalog.end())
        {
            throw runtime_error("Unknown team or player ID in rosters.csv: " + line);
        }
        if (!rosterEntries.emplace(teamId, playerId).second)
        {
            throw runtime_error("Duplicate player in rosters.csv: " + line);
        }

        // 正式球队里的每个人都要有真实赛季档案，漏填时显示球员名和 ID。
        player rosterPlayer = playerEntry->second;
        if (!rosterPlayer.shooting || !rosterPlayer.abilities)
        {
            throw runtime_error("Missing historical profile for " + rosterPlayer.name +
                                " (player ID " + to_string(playerId) + ").");
        }

        // 保留 CSV 顺序，前五人首发，后面的球员是替补。
        team& club = teamEntry->second;
        // 整队名单按五人一组，取余把首发和对应替补映射到相同的位置下标。
        const int rosterSlot = static_cast<int>(club.playerlist.size() % 5);
        PreparePlayerForEditor(rosterPlayer, rosterSlot);
        club.playerlist.push_back(std::move(rosterPlayer));
    }
}

// ==================== 球员表单校验 ====================
// 只写入表单可编辑字段，保留原来的 ID、历史赛季和能力档案。
player ApplyPlayerDraft(const player& before, const player& draft, bool creating)
{
    if (draft.name.find_first_not_of(" \t\r\n") == std::string::npos)
    {
        throw std::invalid_argument("请输入球员姓名。");
    }
    if (draft.position < PlayerPosition::PointGuard || draft.position > PlayerPosition::Center)
    {
        throw std::invalid_argument("请选择有效的球员位置。");
    }
    if (draft.height_cm < 150 || draft.height_cm > 250 ||
        draft.weight_kg < 40 || draft.weight_kg > 200)
    {
        throw std::invalid_argument("身高须在 150–250 厘米，体重须在 40–200 千克。");
    }

    // 成员指针记录八个可编辑字段，用同一个循环逐项校验和写入副本。
    constexpr std::array ratings{
        &player::close_shot, &player::mid_range_shot, &player::three_point_shot,
        &player::free_throw_shot, &player::ball_handling, &player::perimeter_defense,
        &player::rebound_ability, &player::stamina
    };
    player updated = before;
    for (const auto field : ratings)
    {
        const int value = draft.*field;
        if (value < 0 || value > 99)
        {
            throw std::invalid_argument("单项能力须在 0–99 之间。");
        }
        updated.*field = value;
    }
    // 单项范围对所有球员生效。总点数限制只用于新建球员。
    if (creating && TotalEditableAbility(updated) > customPlayerAbilityBudget)
    {
        throw std::invalid_argument("新建球员的能力总和超过 640 点。");
    }

    updated.name = draft.name;
    updated.position = draft.position;
    updated.height_cm = draft.height_cm;
    updated.weight_kg = draft.weight_kg;
    // 字段全部通过校验后，再换算比赛使用的命中率和回合能力。
    UpdateGameProfile(updated, before, creating);
    return updated;
}
}

// ==================== 对外接口 ====================
namespace nba
{
GameData LoadGameData(const std::filesystem::path& dataDirectory)
{
    // 先把历史档案载入球员目录，再按阵容表把完整资料分给各队。
    GameData data{LoadPlayers(dataDirectory), LoadTeams(dataDirectory)};
    LoadRosters(dataDirectory, data.teams, data.players);
    return data;
}

MatchResult SimulateMatch(const GameData& data, const MatchRequest& request,
                          std::mt19937& random, std::ostream* output)
{
    if (request.homeTeamId == request.awayTeamId)
    {
        throw std::invalid_argument("主队和客队必须不同。");
    }
    // 对本场的球队副本设置战术，其他调用仍可从原阵容开始。
    team home = data.teams.at(request.homeTeamId);
    team away = data.teams.at(request.awayTeamId);
    home.tactics = request.homeTactics;
    away.tactics = request.awayTactics;

    // 单场引擎用名单下标填技术统计，返回给界面时再附上对应球员 ID。
    std::vector<stats> homeStats(home.playerlist.size());
    std::vector<stats> awayStats(away.playerlist.size());
    MatchResult result{};
    result.score = PlayGame(home, homeStats, away, awayStats, request.rounds, random, output);
    result.homePlayers.reserve(homeStats.size());
    result.awayPlayers.reserve(awayStats.size());
    for (std::size_t i = 0; i < homeStats.size(); ++i)
    {
        result.homePlayers.push_back({home.playerlist[i].id, homeStats[i]});
    }
    for (std::size_t i = 0; i < awayStats.size(); ++i)
    {
        result.awayPlayers.push_back({away.playerlist[i].id, awayStats[i]});
    }
    return result;
}

int EditRosterPlayer(GameData& data, int teamId, int playerId, const player& draft)
{
    // 从指定球队名单取原始版本，表单传来的 ID 或历史档案不会覆盖它。
    auto& roster = data.teams.at(teamId).playerlist;
    const auto selected = std::find_if(roster.begin(), roster.end(), [playerId](const player& athlete)
    {
        return athlete.id == playerId;
    });
    if (selected == roster.end())
    {
        throw std::out_of_range("该球员不在所选球队的阵容中。");
    }
    player updated = ApplyPlayerDraft(*selected, draft, false);
    // 准备好两边要用的资料，再同步按 ID 查询的目录与实际参赛名单。
    player catalogEntry = updated;
    data.players.insert_or_assign(playerId, std::move(catalogEntry));
    *selected = std::move(updated);
    return playerId;
}

int AddCustomPlayer(GameData& data, int teamId, const player& draft, bool starter)
{
    auto& destination = data.teams.at(teamId);
    // 目录按 ID 排序，最后一项给出当前最大 ID，新建时用下一个编号。
    const int lastId = data.players.empty() ? 0 : std::max(0, data.players.rbegin()->first);
    if (lastId == std::numeric_limits<int>::max())
    {
        throw std::overflow_error("已用完球员编号。");
    }
    player base{};
    base.id = lastId + 1;
    const player custom = ApplyPlayerDraft(base, draft, true);
    // 先在球队副本里排好首发或替补位置，再登记球员并提交阵容。
    team updated = destination;
    InsertPlayerIntoTeam(updated, custom, starter);
    data.players.emplace(custom.id, custom);
    destination = std::move(updated);
    return custom.id;
}
}
