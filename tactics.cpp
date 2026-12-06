#include "tactics.h"
#include "team.h"

#include <cstddef>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

// ==================== 战术数值表 ====================

namespace
{
// 下标与枚举值一一对应。没写的项保持 TacticEffect 的默认值，也就是不产生影响。
// 命中修正用对数胜算：两分球 ±0.08 约等于命中率变化 2 个百分点，三分球 ±0.05 约等于 1 个百分点。
// 每种非基准战术同时有收益和代价，实际效果取决于本队阵容和对手的战术。
constexpr TacticEffect offenseTable[]{
    {},  // 均衡进攻：按球员档案出手，不做修正。
    // 内线强攻：向内线分配更多出手，提高前场篮板机会；三分减少，失误略多。
    {
        .threePointWeight = 0.42,
        .shotBias = 0.14,
        .turnover = 1.06,
        .foul = 1.28,
        .rebound = 1.55,
    },
    // 外线投射：三分出手更多但准度略降（高出手低准度，方差更大），助攻更多；前场篮板减少，失误略多。
    {
        .threePointWeight = 1.50,
        .shotBias = -0.12,
        .turnover = 1.04,
        .rebound = 0.9,
        .threePoint = -0.035,
        .assist = 1.1,
    },
    // 球星单打：出手集中到出手最多的球员，球星的强投能力让命中率略升；助攻减少，失误略多。
    {
        .shotPower = 1.8,
        .turnover = 1.02,
        .twoPoint = 0.025,
        .threePoint = 0.010,
        .assist = 0.85,
    },
};

// 防守表的 twoPoint、threePoint 为正表示让对手更难命中，rebound 写的是本队的后场篮板强度。
constexpr TacticEffect defenseTable[]{
    {},  // 常规防守：不做修正。
    // 全场紧逼：对手失误和被抢断略增；本队犯规明显增多，也容易漏出空位。
    // 紧逼的主要威力在克制表里：对球星单打额外夹击，对其他进攻接近无害。
    {
        .turnover = 1.10,
        .steal = 1.14,
        .foul = 1.15,
        .twoPoint = -0.03,
        .threePoint = -0.03,
    },
    // 收缩护框：对手两分更难打进，本队防守篮板更好；对手三分更多也更准。
    {
        .threePointWeight = 1.45,
        .rebound = 1.1,
        .twoPoint = 0.09,
        .threePoint = -0.06,
    },
    // 外线贴防：对手三分更难打进、三分更少；对手两分更容易打进，本队犯规略多。
    {
        .threePointWeight = 0.62,
        .foul = 1.08,
        .twoPoint = -0.05,
        .threePoint = 0.10,
    },
};

// 克制关系表：成对攻防组合的额外命中修正，正值有利于进攻方，单位是对数胜算。
// 每种进攻战术都有明确的克制对象和被克制对象：
//   外线投射 克制 收缩护框（收缩后放出的三分空位），被 外线贴防 克制；
//   内线强攻 克制 外线贴防（防守重心外移，篮下空间增大），被 收缩护框 克制；
//   球星单打 克制 收缩护框（收缩后留给球星的中距离点名），被 全场紧逼 克制（紧逼贴死接球点）。
struct CounterPair
{
    OffenseTactic offense;
    DefenseTactic defense;
    double twoPoint;
    double threePoint;
    double turnover = 1.0;  // 对失误概率的额外倍数，用于把紧逼的夹击压力集中到被克制的进攻上。
};

constexpr CounterPair counterTable[]{
    {OffenseTactic::Outside, DefenseTactic::Paint, 0.0, 0.08},
    {OffenseTactic::Outside, DefenseTactic::Perimeter, 0.0, -0.10},
    {OffenseTactic::Inside, DefenseTactic::Perimeter, 0.10, 0.0},
    {OffenseTactic::Inside, DefenseTactic::Paint, -0.06, 0.0},
    {OffenseTactic::Star, DefenseTactic::Paint, 0.10, 0.0},
    {OffenseTactic::Star, DefenseTactic::Press, -0.04, -0.04, 1.09},
};

// 菜单里跟在战术名称后面的说明，下标同样与枚举值对应。
constexpr const char* offenseDescriptions[]{
    "按球员档案出手，不做修正",
    "出手偏向内线，更容易造犯规和抢前场篮板；三分减少，失误略多。克制外线贴防，被收缩护框克制",
    "三分出手更多但准度略降，助攻更多；前场篮板减少，失误略多。克制收缩护框，被外线贴防克制",
    "让出手权重高的球员承担更多进攻；助攻减少，失误略多。克制收缩护框，被全场紧逼克制",
};

// 防守菜单的提示也按枚举顺序排列，与上方 defenseTable 对应。
constexpr const char* defenseDescriptions[]{
    "不做修正",
    "对手失误和被抢断更多；本队犯规增多，也容易漏出空位。克制球星单打",
    "对手两分更难打进，本队防守篮板更好；对手三分更多也更准。克制内线强攻",
    "对手三分更难打进、三分更少；对手两分更容易打进，本队犯规略多。克制外线投射",
};

// 读取一个战术编号。空行采用默认值，不是数字或超出范围时重新提示。
int ReadTacticNumber(const std::string& prompt, int defaultValue, std::size_t count)
{
    while (true)
    {
        std::cout << prompt << " [默认 " << defaultValue << "]: ";
        std::string line;
        // 输入流结束时停止程序，避免卡在无限输入循环里。
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("Input stream ended while choosing tactics.");
        }
        // 空行采用默认编号。
        if (line.empty())
        {
            return defaultValue;
        }
        // consumed 用来检查整行是否都被解析成数字。
        std::size_t consumed = 0;
        try
        {
            const int value = std::stoi(line, &consumed);
            if (consumed == line.size() && value >= 0 && value < static_cast<int>(count))
            {
                return value;
            }
        }
        catch (const std::exception&)
        {
            // 不是数字或超出 int 范围，落到下面的提示重新输入。
        }
        std::cout << "请输入 0 到 " << count - 1 << " 之间的战术编号。\n";
    }
}
}

// ==================== 战术叠加 ====================

TacticEffect CombineTactics(OffenseTactic offense, DefenseTactic defense)
{
    // 传入的是当前回合的进攻和对手的防守。同一场比赛要分别算出主队进攻和客队进攻的效果。
    const TacticEffect& attack = offenseTable[static_cast<std::size_t>(offense)];
    const TacticEffect& guard = defenseTable[static_cast<std::size_t>(defense)];
    // 先复制进攻战术。防守也会改变三分出手权重，出手集中度、位置偏向和助攻只取进攻方的设置。
    TacticEffect effect = attack;
    // 倍数相乘：双方往同一方向调整时效果叠加，基准战术的 1.0 不改变结果。
    effect.threePointWeight *= guard.threePointWeight;
    effect.turnover *= guard.turnover;
    effect.steal *= guard.steal;
    effect.foul *= guard.foul;
    // 防守方的后场篮板越强，进攻方抢到前场篮板的机会越小。
    effect.rebound /= guard.rebound;
    // 防守表的修正为正表示更难命中，叠加时从进攻方的修正里扣掉。
    effect.twoPoint -= guard.twoPoint;
    effect.threePoint -= guard.threePoint;
    // 克制关系：查克制表，命中修正直接叠加，失误倍数相乘。没列出的对位组合不做额外修正。
    for (const CounterPair& pair : counterTable)
    {
        if (pair.offense == offense && pair.defense == defense)
        {
            effect.twoPoint += pair.twoPoint;
            effect.threePoint += pair.threePoint;
            effect.turnover *= pair.turnover;
            break;
        }
    }
    return effect;
}

// ==================== 名称与输出 ====================

std::string OffenseTacticName(OffenseTactic tactic)
{
    // 根据枚举返回对应的战术名称。
    switch (tactic)
    {
    case OffenseTactic::Inside:
        return "内线强攻";
    case OffenseTactic::Outside:
        return "外线投射";
    case OffenseTactic::Star:
        return "球星单打";
    default:
        return "均衡进攻";
    }
}

std::string DefenseTacticName(DefenseTactic tactic)
{
    // 根据枚举返回对应的战术名称。
    switch (tactic)
    {
    case DefenseTactic::Press:
        return "全场紧逼";
    case DefenseTactic::Paint:
        return "收缩护框";
    case DefenseTactic::Perimeter:
        return "外线贴防";
    default:
        return "常规防守";
    }
}

void PrintTactics(const team& club, std::ostream& output)
{
    // 和 PrintTeam 一样用球队名开头，方便在赛前输出里对应到球队。
    output << club.name << " 战术: 进攻 " << OffenseTacticName(club.tactics.offense)
           << " | 防守 " << DefenseTacticName(club.tactics.defense) << '\n';
}

// ==================== 控制台选择 ====================

void ChooseTactics(team& club)
{
    // 用分隔线突出菜单区域，与球员编辑器的菜单样式一致。
    std::cout << "\n============================================================\n";
    std::cout << " " << club.name << " 的战术\n";
    std::cout << "============================================================\n";
    // 列出全部进攻战术，默认值是当前战术，直接回车就保持不变。
    std::cout << "进攻战术:\n";
    for (std::size_t i = 0; i < std::size(offenseTable); ++i)
    {
        std::cout << "  " << i << ". " << OffenseTacticName(static_cast<OffenseTactic>(i))
                  << "（" << offenseDescriptions[i] << "）\n";
    }
    const int currentOffenseTactic = static_cast<int>(club.tactics.offense);
    const int offenseNumber = ReadTacticNumber("请选择进攻战术", currentOffenseTactic, std::size(offenseTable));
    club.tactics.offense = static_cast<OffenseTactic>(offenseNumber);
    // 防守战术同样处理。
    std::cout << "防守战术:\n";
    for (std::size_t i = 0; i < std::size(defenseTable); ++i)
    {
        std::cout << "  " << i << ". " << DefenseTacticName(static_cast<DefenseTactic>(i))
                  << "（" << defenseDescriptions[i] << "）\n";
    }
    const int currentDefenseTactic = static_cast<int>(club.tactics.defense);
    const int defenseNumber = ReadTacticNumber("请选择防守战术", currentDefenseTactic, std::size(defenseTable));
    club.tactics.defense = static_cast<DefenseTactic>(defenseNumber);
}
