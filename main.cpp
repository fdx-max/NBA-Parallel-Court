#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "game_api.h"

using namespace std;

// ==================== 控制台专用辅助函数 ====================
namespace
{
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

// ==================== 菜单与选队交互 ====================

void PrintAllTeams(const std::map<int, team>& teamCatalog)
{
    std::cout << "\n可选球队:\n";
    // 每行并排输出三支球队。最后一行不足三支也补换行。
    int column = 0;
    for (const auto& entry : teamCatalog)
    {
        std::cout << std::setw(3) << entry.first << ". "
                  << std::left << std::setw(18) << entry.second.name << std::right;
        ++column;
        if (column % 3 == 0)
        {
            std::cout << '\n';
        }
    }
    if (column % 3 != 0)
    {
        std::cout << '\n';
    }
}

// 读取一个存在于球队目录中的球队 ID。
int ReadTeamId(const std::map<int, team>& teamCatalog,
               const std::string& prompt,
               int defaultTeamId,
               int excludedTeamId)
{
    while (true)
    {
        std::cout << prompt << " [默认 " << defaultTeamId << "]: ";
        std::string line;
        // 输入流结束时停止程序。
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("Input stream ended while choosing teams.");
        }

        int teamId = defaultTeamId;
        if (!line.empty())
        {
            // consumed 用来检查解析是否覆盖整个输入。
            std::size_t consumed = 0;
            try
            {
                teamId = std::stoi(line, &consumed);
            }
            catch (const std::exception&)
            {
                std::cout << "请输入球队 ID。\n";
                continue;
            }
            if (consumed != line.size())
            {
                std::cout << "请输入完整球队 ID。\n";
                continue;
            }
        }

        if (teamCatalog.find(teamId) == teamCatalog.end())
        {
            std::cout << "没有 ID 为 " << teamId << " 的球队。\n";
            continue;
        }
        // 客队不能和已选的主队相同。选主队时传入 -1 作为未排除的标记。
        if (teamId == excludedTeamId)
        {
            std::cout << "两支比赛球队不能相同。\n";
            continue;
        }
        return teamId;
    }
}

// 交互式选择本场双方。
std::vector<int> ChooseGameTeams(const std::map<int, team>& teamCatalog)
{
    PrintAllTeams(teamCatalog);
    const int firstTeamId = ReadTeamId(teamCatalog, "请选择第一支球队 ID", 1, -1);
    int defaultSecondTeamId;  // 第二支球队的默认编号需要避开已选球队。
    if (firstTeamId == 2)
    {
        defaultSecondTeamId = 1;
    }
    else
    {
        defaultSecondTeamId = 2;
    }
    const int secondTeamId = ReadTeamId(teamCatalog, "请选择第二支球队 ID", defaultSecondTeamId, firstTeamId);
    return std::vector<int>{firstTeamId, secondTeamId};
}

// 显示运行模式菜单并读取选择。
int ChooseRunMode()
{
    // 用分隔线突出菜单区域，与球员编辑器的菜单样式一致。
    std::cout << "\n============================================================\n";
    std::cout << " NBA 平行赛场\n";
    std::cout << "============================================================\n";
    std::cout << "  1. 单场比赛（自选两队，可编辑球员）\n";
    std::cout << "  2. 快速演示（Lakers 对 Rockets）\n";
    std::cout << "  3. 常规赛与季后赛（30 队常规赛，前 16 名打 BO7）\n";
    std::cout << "  4. 生涯模式（多赛季 + 季后赛 + 退役）\n";
    std::cout << "  5. 个人生涯（新秀邀约、休赛期事件、转队与退役）\n";
    std::cout << "  0. 退出\n";

    while (true)
    {
        std::string line;
        std::cout << "请选择运行模式: ";
        // 输入流结束时停止程序。
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("Input stream ended while choosing a run mode.");
        }

        int choice = -1;
        if (!line.empty())
        {
            // consumed 用来检查解析是否覆盖整个输入。
            std::size_t consumed = 0;
            try
            {
                choice = std::stoi(line, &consumed);
            }
            catch (const std::exception&)
            {
                std::cout << "请输入模式编号。\n";
                continue;
            }
            if (consumed != line.size())
            {
                std::cout << "请输入完整的模式编号。\n";
                continue;
            }
        }

        if (choice < 0 || choice > 5)
        {
            std::cout << "请输入 0 到 5 之间的模式编号。\n";
            continue;
        }
        return choice;
    }
}

// 读取生涯模式要模拟的赛季数。
int ReadCareerYears()
{
    while (true)
    {
        std::string line;
        std::cout << "请输入要模拟的赛季数: ";
        // 输入流结束时停止程序。
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("Input stream ended while reading career seasons.");
        }
        if (line.empty())
        {
            std::cout << "这一项不能为空。\n";
            continue;
        }
        try
        {
            // 复用 ReadInteger，保证整行都被解析成数字。
            const int years = ReadInteger(line);
            if (years <= 0)
            {
                std::cout << "赛季数必须是正整数。\n";
                continue;
            }
            return years;
        }
        catch (const std::exception&)
        {
            std::cout << "请输入正整数。\n";
        }
    }
}

// ==================== 运行模式 ====================

// 交互菜单与命令行最后都填入这组运行选项，便于共用模拟入口。
struct RunOptions
{
    bool demoMode = false;
    bool seasonMode = false;
    int careerYears = 0;
    bool personalCareer = false;
    // 普通模式使用固定默认种子。个人生涯未显式指定种子时会另外生成随机种子。
    int seed = 42;
    bool seedSpecified = false;
};

// 逐项读取命令行开关。需要数值的选项会额外消耗它后面的一项。
RunOptions ReadRunOptions(int argc, char** argv)
{
    RunOptions options;
    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        if (argument == "--demo")
        {
            options.demoMode = true;
        }
        else if (argument == "--season")
        {
            options.seasonMode = true;
        }
        else if (argument == "--career")
        {
            if (i + 1 >= argc)
            {
                throw runtime_error("--career requires a positive number of seasons.");
            }
            ++i;  // 下一个参数是这个选项的值。
            options.careerYears = ReadInteger(argv[i]);
            if (options.careerYears <= 0)
            {
                throw runtime_error("--career requires a positive number of seasons.");
            }
        }
        else if (argument == "--player-career")
        {
            options.personalCareer = true;
        }
        else if (argument == "--seed")
        {
            if (i + 1 >= argc)
            {
                throw runtime_error("--seed requires a non-negative integer.");
            }
            ++i;  // 下一个参数是这个选项的值。
            options.seed = ReadInteger(argv[i]);
            if (options.seed < 0)
            {
                throw runtime_error("--seed requires a non-negative integer.");
            }
            options.seedSpecified = true;
        }
    }
    // 检查模式参数能否一起使用，避免同一次运行进入两个互斥的生涯入口。
    if (options.careerYears > 0 && (options.demoMode || options.seasonMode))
    {
        throw runtime_error("Use --career by itself.");
    }
    if (options.personalCareer && (options.careerYears > 0 || options.demoMode || options.seasonMode))
    {
        throw runtime_error("Use --player-career by itself.");
    }
    if (options.seedSpecified && options.careerYears == 0 && !options.personalCareer)
    {
        throw runtime_error("--seed requires --career or --player-career.");
    }
    return options;
}

// ==================== 单场比赛入口 ====================
void RunSingleGame(nba::GameData& gameData, bool demoMode, int rounds, std::mt19937& engine)
{
    auto& teamCatalog = gameData.teams;
    // 按先后顺序保存参赛队 ID。球员编辑器只允许编辑这两队的名单。
    std::vector<int> playableTeamIds;
    if (demoMode)
    {
        playableTeamIds = {1, 2};
    }
    else
    {
        playableTeamIds = ChooseGameTeams(teamCatalog);
    }

    // 正常模式先显示编辑器，让玩家创建或修改本场球员。
    if (!demoMode)
    {
        RunPlayerCustomization(gameData.players, teamCatalog, playableTeamIds);
    }

    team& firstTeam = teamCatalog.at(playableTeamIds[0]);
    team& secondTeam = teamCatalog.at(playableTeamIds[1]);
    // 正常模式让玩家为两队各选一套战术。演示模式和赛季模拟都用基准战术。
    if (!demoMode)
    {
        ChooseTactics(firstTeam);
        ChooseTactics(secondTeam);
    }

    PrintTeam(firstTeam);
    PrintTactics(firstTeam, std::cout);
    PrintTeam(secondTeam);
    PrintTactics(secondTeam, std::cout);
    // 每轮双方各进攻一次，115 轮接近一场完整比赛。
    // 把选队与战术整理成同一份单场输入，再交给共用的模拟接口。
    const nba::MatchRequest request{playableTeamIds[0], playableTeamIds[1],
                                    firstTeam.tactics, secondTeam.tactics, rounds};
    nba::SimulateMatch(gameData, request, engine, &std::cout);
}
}

// ==================== 程序入口 ====================

int main(int argc, char** argv)
{
#ifdef _WIN32
    // 菜单和球员姓名用 UTF-8 交换，保证中文姓名也能从控制台读入并显示。
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    try
    {
        RunOptions options = ReadRunOptions(argc, argv);

        // 没有任何模式参数时显示菜单，由玩家选择运行模式。
        if (!options.demoMode && !options.seasonMode && options.careerYears == 0 && !options.personalCareer)
        {
            const int mode = ChooseRunMode();
            if (mode == 0)
            {
                return 0;
            }
            // 菜单选项映射到与命令行参数相同的模式开关。
            if (mode == 2)
            {
                options.demoMode = true;
            }
            else if (mode == 3)
            {
                options.seasonMode = true;
            }
            else if (mode == 4)
            {
                options.careerYears = ReadCareerYears();
            }
            else if (mode == 5)
            {
                options.personalCareer = true;
            }
            // 选项 1 不设任何开关，走默认的单场比赛流程。
        }

        // 控制台从当前工作目录加载数据。球队和球员引用都指向这次加载的同一份数据。
        auto gameData = nba::LoadGameData(std::filesystem::current_path());
        auto& playerCatalog = gameData.players;
        auto& teamCatalog = gameData.teams;

        cout << "Loaded " << teamCatalog.size() << " teams and "
             << playerCatalog.size() << " players.\n";

        constexpr int rounds = nba::defaultRounds;
        if (options.personalCareer)
        {
            // 个人生涯默认每次开档随机。传入 --seed 时沿用指定种子方便复现。
            if (!options.seedSpecified)
            {
                std::random_device device;
                options.seed = static_cast<int>(device() % 1000000000u);
            }
            RunPersonalCareer(teamCatalog, playerCatalog, rounds, options.seed, std::cin, std::cout);
            return 0;
        }

        // 固定种子使同一套球员和赛程可以复现。
        std::mt19937 engine(options.seed);
        if (options.careerYears > 0)
        {
            CareerState career = MakeCareer(teamCatalog, playerCatalog, engine);
            for (int year = 0; year < options.careerYears; ++year)
            {
                // 每次推进一季都会更新 career，下一季从更新过的阵容和能力继续。
                const auto result = SimulateCareerSeason(career, rounds, engine);
                PrintCareerSeason(result, career, std::cout);
            }
            return 0;
        }
        if (options.seasonMode)
        {
            const SeasonResult result = SimulateSeason(teamCatalog, rounds, engine);
            PrintSeasonResult(result, teamCatalog, playerCatalog, std::cout);

            // 按这次常规赛的排名排对阵，再逐轮模拟七场四胜的系列赛。
            const PlayoffResult playoffs = SimulatePlayoffs(result, teamCatalog, rounds, engine);
            PrintPlayoffResult(playoffs, teamCatalog, std::cout, true);
            return 0;
        }

        RunSingleGame(gameData, options.demoMode, rounds, engine);
    }
    // 加载、校验或模拟抛出的异常在入口统一显示，并返回非零退出码。
    catch (const exception& error)
    {
        cerr << "NBA game error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
