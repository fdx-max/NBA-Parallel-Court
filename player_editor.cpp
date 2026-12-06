#include "player_editor.h"

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

// ==================== 工具与位置预设 ====================

namespace
{

// 限制公式的输出范围，避免身高体重修正让命中百分数超出设定区间。
int ClampInt(int value, int low, int high)
{
    if (value < low)
    {
        return low;
    }
    if (value > high)
    {
        return high;
    }
    return value;
}

}

std::string PlayerPositionName(PlayerPosition position)
{
    switch (position)
    {
    case PlayerPosition::PointGuard:
        return "控球后卫 (PG)";
    case PlayerPosition::ShootingGuard:
        return "得分后卫 (SG)";
    case PlayerPosition::SmallForward:
        return "小前锋 (SF)";
    case PlayerPosition::PowerForward:
        return "大前锋 (PF)";
    case PlayerPosition::Center:
        return "中锋 (C)";
    }

    // 理论上不会进入这里，返回未知位置作为保护。
    return "未知位置";
}

void ApplyPositionPreset(player& playerValue, PlayerPosition position)
{
    playerValue.position = position;

    // 每套预设都提供身高、体重和各项能力的合理起点。
    switch (position)
    {
    case PlayerPosition::PointGuard:
        // 控卫通常更轻、更快，控球和外线能力较高。
        playerValue.height_cm = 188;
        playerValue.weight_kg = 84;
        playerValue.close_shot = 62;
        playerValue.mid_range_shot = 70;
        playerValue.three_point_shot = 76;
        playerValue.free_throw_shot = 82;
        playerValue.ball_handling = 90;
        playerValue.perimeter_defense = 66;
        playerValue.rebound_ability = 42;
        playerValue.stamina = 82;
        break;
    case PlayerPosition::ShootingGuard:
        // 得分后卫偏重中远距离投篮和持球得分。
        playerValue.height_cm = 196;
        playerValue.weight_kg = 92;
        playerValue.close_shot = 70;
        playerValue.mid_range_shot = 76;
        playerValue.three_point_shot = 80;
        playerValue.free_throw_shot = 82;
        playerValue.ball_handling = 80;
        playerValue.perimeter_defense = 70;
        playerValue.rebound_ability = 54;
        playerValue.stamina = 80;
        break;
    case PlayerPosition::SmallForward:
        // 小前锋的各项属性比较均衡。
        playerValue.height_cm = 201;
        playerValue.weight_kg = 100;
        playerValue.close_shot = 76;
        playerValue.mid_range_shot = 73;
        playerValue.three_point_shot = 70;
        playerValue.free_throw_shot = 76;
        playerValue.ball_handling = 70;
        playerValue.perimeter_defense = 76;
        playerValue.rebound_ability = 70;
        playerValue.stamina = 79;
        break;
    case PlayerPosition::PowerForward:
        // 大前锋身高和力量更强，篮下与篮板能力更高。
        playerValue.height_cm = 206;
        playerValue.weight_kg = 108;
        playerValue.close_shot = 84;
        playerValue.mid_range_shot = 66;
        playerValue.three_point_shot = 52;
        playerValue.free_throw_shot = 70;
        playerValue.ball_handling = 58;
        playerValue.perimeter_defense = 72;
        playerValue.rebound_ability = 84;
        playerValue.stamina = 76;
        break;
    case PlayerPosition::Center:
        // 中锋的最强区域在篮下和篮板。
        playerValue.height_cm = 213;
        playerValue.weight_kg = 115;
        playerValue.close_shot = 90;
        playerValue.mid_range_shot = 54;
        playerValue.three_point_shot = 38;
        playerValue.free_throw_shot = 66;
        playerValue.ball_handling = 46;
        playerValue.perimeter_defense = 62;
        playerValue.rebound_ability = 94;
        playerValue.stamina = 74;
        break;
    }
}

// ==================== 命中率与综合评分公式 ====================

player MakeCustomPlayerDraft(PlayerPosition position)
{
    player draft{};
    ApplyPositionPreset(draft, position);
    return draft;
}

int TotalEditableAbility(const player& playerValue)
{
    return playerValue.close_shot + playerValue.mid_range_shot +
           playerValue.three_point_shot + playerValue.free_throw_shot +
           playerValue.ball_handling + playerValue.perimeter_defense +
           playerValue.rebound_ability + playerValue.stamina;
}

int player::GetCloseShotChance() const
{
    // 身高超过基准值时获得篮下终结加成。
    const int heightBonus = ClampInt((height_cm - 190) / 7, -3, 8);
    // 体重超过基准值时获得对抗加成。
    const int weightBonus = ClampInt((weight_kg - 85) / 15, -2, 5);
    // 内线位置会获得少量近篮加成。
    int positionBonus = 0;
    // 大前锋和中锋更擅长篮下终结。
    if (position == PlayerPosition::PowerForward)
    {
        positionBonus = 2;
    }
    else if (position == PlayerPosition::Center)
    {
        positionBonus = 4;
    }
    // 能力值占主要部分，身体条件只提供有限修正。
    const int chance = 28 + close_shot * 55 / 100 + heightBonus + weightBonus + positionBonus;
    return ClampInt(chance, 10, 95);
}

int player::GetMidRangeChance() const
{
    // 身高优势对受干扰的中投有一定帮助。
    const int heightBonus = ClampInt((height_cm - 198) / 16, -2, 4);
    // 中投能力值决定大部分命中率。
    const int chance = 18 + mid_range_shot * 52 / 100 + heightBonus;
    return ClampInt(chance, 10, 90);
}

int player::GetThreePointChance() const
{
    const int chance = 8 + three_point_shot * 46 / 100;
    // 三分球比其他区域更难，最高命中率也略低。
    return ClampInt(chance, 5, 55);
}

int player::GetFreeThrowChance() const
{
    // 罚球没有防守距离影响，主要由罚球能力决定。
    const int chance = 35 + free_throw_shot * 60 / 100;
    // 允许高能力球员达到较高命中率，但仍保留投失可能。
    return ClampInt(chance, 30, 95);
}

int player::GetShotCreationWeight() const
{
    // 四项投篮里取最高能力，代表球员最擅长的得分手段。
    int bestShotRating = close_shot;
    bestShotRating = std::max(bestShotRating, mid_range_shot);
    bestShotRating = std::max(bestShotRating, three_point_shot);
    bestShotRating = std::max(bestShotRating, free_throw_shot);
    // 控球能力也会让球员更频繁地发起进攻。
    return 20 + bestShotRating + ball_handling / 2;
}

int player::GetOverallRating() const
{
    // 投篮部分由四个区域能力平均得到。
    const int shooting = (close_shot + mid_range_shot + three_point_shot + free_throw_shot) / 4;
    // 技术部分由控球、防守、篮板和体能平均得到。
    const int skills = (ball_handling + perimeter_defense + rebound_ability + stamina) / 4;
    // 位置适配只做小幅修正，避免综合评分完全由位置决定。
    int positionAdjustment = 0;
    // 控卫重视控球，中锋重视篮板。
    if (position == PlayerPosition::PointGuard)
    {
        positionAdjustment = ball_handling / 25;
    }
    else if (position == PlayerPosition::Center)
    {
        positionAdjustment = rebound_ability / 25;
    }
    // 投篮占 55%，其他技术占 45%。
    const int overall = (shooting * 55 + skills * 45) / 100 + positionAdjustment;
    return ClampInt(overall, 1, 99);
}

int player::GetStarterSlot() const
{
    // 枚举值正好是首发名单位置下标。
    return static_cast<int>(position);
}

// ==================== 展示与档案同步 ====================

void PrintPlayerCard(const player& playerValue)
{
    std::cout << "\n球员卡片: [" << playerValue.id << "] " << playerValue.name << '\n';
    std::cout << "位置: " << PlayerPositionName(playerValue.position) << '\n';
    std::cout << "身高: " << playerValue.height_cm << " cm" << '\n';
    std::cout << "体重: " << playerValue.weight_kg << " kg" << '\n';
    std::cout << "综合能力: " << playerValue.GetOverallRating() << '\n';
    std::cout << "能力值: 近篮 " << playerValue.close_shot
              << "，中投 " << playerValue.mid_range_shot
              << "，三分 " << playerValue.three_point_shot
              << "，罚球 " << playerValue.free_throw_shot << '\n';
    // 这里展示的是编辑器公式给出的基础百分数，临场模拟还会读取球员档案并应用防守、体能和战术修正。
    std::cout << "编辑器基础命中率（历史球员使用赛季基准）: 近篮 " << playerValue.GetCloseShotChance() << "%，"
              << "中投 " << playerValue.GetMidRangeChance() << "%，"
              << "三分 " << playerValue.GetThreePointChance() << "%，"
              << "罚球 " << playerValue.GetFreeThrowChance() << "%\n";
    std::cout << "其他能力: 控球 " << playerValue.ball_handling
              << "，外防 " << playerValue.perimeter_defense
              << "，篮板 " << playerValue.rebound_ability
              << "，体能 " << playerValue.stamina << '\n';
}

// 按名单顺序打印供玩家选择的编号。方括号内是菜单编号，井号后是球员 ID。
static void PrintEditorTeam(const team& teamValue)
{
    std::cout << "\n" << teamValue.name << " 球队名单\n";
    for (std::size_t i = 0; i < teamValue.playerlist.size(); ++i)
    {
        const player& playerValue = teamValue.playerlist[i];
        std::cout << "[" << i + 1 << "] #" << playerValue.id << " "
                  << playerValue.name << " | "
                  << PlayerPositionName(playerValue.position) << " | "
                  << playerValue.height_cm << "cm / " << playerValue.weight_kg << "kg | "
                  << "综合 " << playerValue.GetOverallRating() << '\n';
    }
}

void PreparePlayerForEditor(player& p, int rosterSlot)
{
    // CSV 没存身高体重，先用位置预设。历史球员能从赛季档案读到的评分优先使用。
    const int slot = p.abilities ? p.abilities->position : rosterSlot;
    ApplyPositionPreset(p, static_cast<PlayerPosition>(slot));
    // 历史档案只保存一个两分评分，因此近篮与中投先用同一个两分评分初始化。
    if (p.shooting)
    {
        p.close_shot = p.mid_range_shot = p.shooting->two.rating;
        p.three_point_shot = p.shooting->three.rating;
        p.free_throw_shot = p.shooting->ft.rating;
    }
    if (p.abilities)
    {
        p.ball_handling = p.abilities->handle.rating;
        p.perimeter_defense = p.abilities->perimeter.rating;
        // 编辑器只展示一项篮板，用历史前场和后场篮板评分的平均值初始化。
        p.rebound_ability = (p.abilities->oreb.rating + p.abilities->dreb.rating) / 2;
        p.stamina = p.abilities->stamina.rating;
    }
}

// 只有创建或真正修改属性时才接入比赛。只改姓名、查看卡片或一路回车都保留原来的档案。
void UpdateGameProfile(player& p, const player& before, bool creatingNewPlayer)
{
    if (!creatingNewPlayer && p.position == before.position && p.height_cm == before.height_cm &&
        p.weight_kg == before.weight_kg && p.close_shot == before.close_shot &&
        p.mid_range_shot == before.mid_range_shot && p.three_point_shot == before.three_point_shot &&
        p.free_throw_shot == before.free_throw_shot && p.ball_handling == before.ball_handling &&
        p.perimeter_defense == before.perimeter_defense && p.rebound_ability == before.rebound_ability &&
        p.stamina == before.stamina) return;

    const int two = (p.close_shot + p.mid_range_shot) / 2;
    if (p.season == 0 || !p.shooting)
    {
        // 比赛把近篮和中投都记作两分。按位置和能力的出手权重，折算成一个两分命中率和三分出手占比。
        int closeWeight = 8 + p.close_shot;
        int midRangeWeight = 8 + p.mid_range_shot;
        int threePointWeight = 8 + p.three_point_shot;
        switch (p.position)
        {
        case PlayerPosition::Center: closeWeight += 28; break;
        case PlayerPosition::PowerForward: closeWeight += 16; break;
        case PlayerPosition::SmallForward: midRangeWeight += 8; break;
        case PlayerPosition::ShootingGuard: threePointWeight += 30; break;
        case PlayerPosition::PointGuard: threePointWeight += 22; break;
        }
        const double twoChance = (closeWeight * p.GetCloseShotChance() + midRangeWeight * p.GetMidRangeChance())
                               / (100.0 * (closeWeight + midRangeWeight));
        p.shooting = ShootingProfile{
            {two, two, twoChance},
            {p.three_point_shot, p.three_point_shot, p.GetThreePointChance() / 100.0},
            {p.free_throw_shot, p.free_throw_shot, p.GetFreeThrowChance() / 100.0},
            double(threePointWeight) / (closeWeight + midRangeWeight + threePointWeight)
        };
    }
    else
    {
        // 历史球员仍以原赛季命中率为基准。能力引擎用 rating 与 anchorRating 的差值计算修改效果。
        p.shooting->two.rating = two;
        p.shooting->three.rating = p.three_point_shot;
        p.shooting->ft.rating = p.free_throw_shot;
    }

    if (p.season == 0 || !p.abilities)
    {
        // 自建球员没有历史计数，用比赛原有的默认每36分钟权重。70 分作为可调项目的参照。
        AbilityProfile a{};
        a.position = p.GetStarterSlot();
        a.creation = {std::clamp(p.GetShotCreationWeight() - 55, 0, 99), 70};
        a.handle = a.pass = {p.ball_handling, 70};
        a.perimeter = a.steal = {p.perimeter_defense, 70};
        a.oreb = a.dreb = {p.rebound_ability, 70};
        a.stamina = {p.stamina, p.stamina};
        a.interior = a.block = {p.rebound_ability, 70};
        a.strength = {std::clamp(70 + (p.weight_kg-100)/2 + (p.height_cm-200)/2, 0, 99), 70};
        a.speed = a.draw = {70, 70};
        p.abilities = a;
    }
    else
    {
        auto& a = *p.abilities;
        // 位置变化会影响回合中的对位。下面同时把经过编辑的属性写入相关能力项。
        a.position = p.GetStarterSlot();
        a.handle.rating = p.ball_handling;
        a.perimeter.rating = p.perimeter_defense;
        a.stamina.rating = p.stamina;
        // 保留历史球员前、后场篮板评分之间的差别；身体变化只修正力量。
        const int originalRebound = (a.oreb.anchorRating + a.dreb.anchorRating) / 2;
        a.oreb.rating = std::clamp(a.oreb.anchorRating + p.rebound_ability - originalRebound, 0, 99);
        a.dreb.rating = std::clamp(a.dreb.anchorRating + p.rebound_ability - originalRebound, 0, 99);
        a.strength.rating = std::clamp(a.strength.rating + (p.weight_kg/2 - before.weight_kg/2)
                                     + (p.height_cm/2 - before.height_cm/2), 0, 99);
    }
}


// ==================== 交互输入 ====================

namespace
{
// 读取一整行文本；遇到空行时保留原来的默认值。
std::string ReadTextWithDefault(const std::string& prompt,
                                const std::string& defaultValue)
{
    while (true)
    {
        std::cout << prompt;
        if (!defaultValue.empty())
        {
            std::cout << " [" << defaultValue << "]";
        }
        std::cout << ": ";

        std::string line;
        if (!std::getline(std::cin, line))
        {
            // 抛出异常，避免程序卡在无限输入循环中。
            throw std::runtime_error("输入流已经结束。");
        }
        if (line.empty())
        {
            if (!defaultValue.empty())
            {
                return defaultValue;
            }
            std::cout << "这一项不能为空，请重新输入。\n";
            continue;
        }
        return line;
    }
}

// 把文本完整解析成整数。
bool ParseWholeInteger(const std::string& text, int& value)
{
    std::istringstream input(text);
    if (!(input >> value))
    {
        return false;
    }
    // 跳过数字后允许出现的空白。
    input >> std::ws;
    if (!input.eof())
    {
        return false;
    }
    return true;
}

// 读取一个限定范围内的整数，并允许直接回车使用默认值。
int ReadIntegerWithDefault(const std::string& prompt,
                           int defaultValue,
                           int minimum,
                           int maximum)
{
    while (true)
    {
        std::cout << prompt << " [" << minimum << "-" << maximum
                  << "，默认 " << defaultValue << "]: ";
        std::string line;
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("输入流已经结束。");
        }
        if (line.empty())
        {
            return defaultValue;
        }
        int value = 0;
        if (!ParseWholeInteger(line, value))
        {
            std::cout << "请输入完整整数。\n";
            continue;
        }
        if (value < minimum || value > maximum)
        {
            std::cout << "数值必须在 " << minimum << " 到 " << maximum << " 之间。\n";
            continue;
        }
        return value;
    }
}

// 读取不限制默认值的必需整数。
// 需要明确选一个编号时使用，空行也会重新提示。
int ReadRequiredInteger(const std::string& prompt, int minimum, int maximum)
{
    while (true)
    {
        std::cout << prompt << " [" << minimum << "-" << maximum << "]: ";
        std::string line;
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("输入流已经结束。");
        }
        if (line.empty())
        {
            std::cout << "这一项不能为空。\n";
            continue;
        }
        int value = 0;
        if (!ParseWholeInteger(line, value))
        {
            std::cout << "请输入完整整数。\n";
            continue;
        }
        if (value < minimum || value > maximum)
        {
            std::cout << "数值必须在 " << minimum << " 到 " << maximum << " 之间。\n";
            continue;
        }
        return value;
    }
}

// 读取 yes/no；直接回车采用默认选择。
// 用于首发或替补选择。直接回车采用调用者给出的默认选项。
bool ReadYesNo(const std::string& prompt, bool defaultValue)
{
    while (true)
    {
        std::cout << prompt << " [y/n，默认 " << (defaultValue ? "y" : "n") << "]: ";
        std::string line;
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("输入流已经结束。");
        }
        if (line.empty())
        {
            return defaultValue;
        }
        if (line == "y" || line == "Y")
        {
            return true;
        }
        if (line == "n" || line == "N")
        {
            return false;
        }
        std::cout << "请输入 y 或 n。\n";
    }
}

// 显示五个位置编号。
void PrintPositionChoices(bool allowKeep)
{
    // 编辑已有球员时允许输入 0 保持原位置。
    if (allowKeep)
    {
        std::cout << "  0. 保持当前位置\n";
    }
    std::cout << "  1. 控球后卫 (PG)\n";
    std::cout << "  2. 得分后卫 (SG)\n";
    std::cout << "  3. 小前锋 (SF)\n";
    std::cout << "  4. 大前锋 (PF)\n";
    std::cout << "  5. 中锋 (C)\n";
}

// 读取新位置；编辑模式允许保持原位置。
PlayerPosition ReadPosition(bool allowKeep, PlayerPosition currentPosition)
{
    PrintPositionChoices(allowKeep);
    int currentChoice;
    int minimumChoice;  // 编辑时 0 表示保留位置，新建时从 1 开始。
    if (allowKeep)
    {
        currentChoice = static_cast<int>(currentPosition) + 1;
        minimumChoice = 0;
    }
    else
    {
        currentChoice = 3;  // 新建球员默认小前锋。
        minimumChoice = 1;
    }
    const int choice = ReadIntegerWithDefault("请选择位置", currentChoice, minimumChoice, 5);
    if (allowKeep && choice == 0)
    {
        return currentPosition;
    }
    return static_cast<PlayerPosition>(choice - 1);
}

// ==================== 球员资料配置 ====================

// 配置球员的姓名、身体信息和能力值。
void ConfigurePlayer(player& playerValue, bool creatingNewPlayer)
{
    // 保存编辑前的资料。提交后用这一份基准检查属性变化并同步比赛档案。
    const player before = playerValue;
    const int max_ability = customPlayerAbilityBudget;
    std::cout << "\n--- 球员资料输入 ---\n";
    // 姓名允许包含空格，因此按整行读取。
    playerValue.name = ReadTextWithDefault(
        "球员姓名", creatingNewPlayer ? "" : playerValue.name);

    if (creatingNewPlayer)
    {
        const PlayerPosition selectedPosition = ReadPosition(false, playerValue.position);
        ApplyPositionPreset(playerValue, selectedPosition);
    }
    // 编辑已有球员时允许保持原位置。
    else
    {
        playerValue.position = ReadPosition(true, playerValue.position);
    }

    playerValue.height_cm = ReadIntegerWithDefault(
        "身高（厘米）", playerValue.height_cm, 150, 250);
    playerValue.weight_kg = ReadIntegerWithDefault(
        "体重（千克）", playerValue.weight_kg, 40, 200);

    // 超额时只重新输入八项能力，保留姓名、位置、身体信息和上一轮的能力值。
    while (true)
    {
        // 每轮输入从完整预算重新计数。每填一项就显示还剩多少点。
        int rest_ability = max_ability;

        std::cout << "\n能力值范围是 0 到 99；空行保留方括号中的当前值。\n";
        // 近篮能力影响上篮、扣篮和篮下投篮。
        playerValue.close_shot = ReadIntegerWithDefault(
            "近篮终结能力", playerValue.close_shot, 0, 99);
        rest_ability -= playerValue.close_shot;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 中投能力影响三分线内跳投。
        playerValue.mid_range_shot = ReadIntegerWithDefault(
            "中距离投篮能力", playerValue.mid_range_shot, 0, 99);
        rest_ability -= playerValue.mid_range_shot;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 三分能力影响三分球命中率。
        playerValue.three_point_shot = ReadIntegerWithDefault(
            "三分投篮能力", playerValue.three_point_shot, 0, 99);
        rest_ability -= playerValue.three_point_shot;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 罚球能力影响被犯规后的罚球命中率。
        playerValue.free_throw_shot = ReadIntegerWithDefault(
            "罚球能力", playerValue.free_throw_shot, 0, 99);
        rest_ability -= playerValue.free_throw_shot;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 控球能力影响失误概率和助攻倾向。
        playerValue.ball_handling = ReadIntegerWithDefault(
            "控球能力", playerValue.ball_handling, 0, 99);
        rest_ability -= playerValue.ball_handling;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 外防能力影响防守时制造失误的修正。
        playerValue.perimeter_defense = ReadIntegerWithDefault(
            "外线防守能力", playerValue.perimeter_defense, 0, 99);
        rest_ability -= playerValue.perimeter_defense;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 篮板能力会和身高体重一起决定篮板争抢权重。
        playerValue.rebound_ability = ReadIntegerWithDefault(
            "篮板能力", playerValue.rebound_ability, 0, 99);
        rest_ability -= playerValue.rebound_ability;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        // 体能影响比赛引擎的疲劳起点，也用于综合评分和球员特点展示。
        playerValue.stamina = ReadIntegerWithDefault(
            "体能", playerValue.stamina, 0, 99);
        rest_ability -= playerValue.stamina;
        std::cout << "剩余可支配点数" << rest_ability << "\n";

        int total_ability = TotalEditableAbility(playerValue);

        std::cout << "已分配能力点数：" << total_ability << "初始能力值上限：" << max_ability << "\n";
        if (!creatingNewPlayer || total_ability <= max_ability)
        {
            break;
        }

        std::cout << "能力点数超出上限，请重新分配。当前总能力值为：" << total_ability << "\n";
        std::cout << "能力值最多为：" << max_ability << "\n";
    }

    UpdateGameProfile(playerValue, before, creatingNewPlayer);
}

// 打印的球队列表只包含本场参赛球队。
// 只显示本场可编辑球队，玩家看到的是球队 ID。
void PrintPlayableTeams(const std::map<int, team>& teamCatalog,
                        const std::vector<int>& playableTeamIds)
{
    std::cout << "\n本场可选球队:\n";
    for (int teamId : playableTeamIds)
    {
        // 使用 at 读取球队；调用方已保证 ID 合法。
        const team& teamValue = teamCatalog.at(teamId);
        std::cout << "  " << teamId << ". " << teamValue.name << '\n';
    }
}

// 从本场参赛球队中选择一支球队。
int ReadPlayableTeamId(const std::map<int, team>& teamCatalog,
                       const std::vector<int>& playableTeamIds)
{
    PrintPlayableTeams(teamCatalog, playableTeamIds);
    // 默认选参赛列表里的第一支球队。即使输入全联盟中存在的 ID，也得在本场参赛列表中。
    const int defaultTeamId = playableTeamIds.front();
    while (true)
    {
        const int selectedId = ReadIntegerWithDefault(
            "请输入球队 ID", defaultTeamId, 1, 999999);
        for (int allowedId : playableTeamIds)
        {
            if (selectedId == allowedId)
            {
                return selectedId;
            }
        }
        std::cout << "该球队不在本场比赛中，请重新选择。\n";
    }
}

}

// 把球员插入对应首发位置，或插入对应替补位置。
void InsertPlayerIntoTeam(team& teamValue, const player& playerValue, bool starter)
{
    const int slot = playerValue.GetStarterSlot();
    std::size_t insertIndex;
    if (starter)
    {
        insertIndex = static_cast<std::size_t>(slot);
    }
    else
    {
        insertIndex = static_cast<std::size_t>(5 + slot);
    }
    // 轮换按下标配对。占用一个位置时只移动这个位置的球员，其他四组首发和替补保持配对。
    if (insertIndex >= teamValue.playerlist.size())
    {
        teamValue.playerlist.push_back(playerValue);
        return;
    }
    // 有球员占据目标位置时先保留原球员，再按首发与替补顺序处理腾出的位置。
    player displaced = teamValue.playerlist[insertIndex];
    teamValue.playerlist[insertIndex] = playerValue;
    const std::size_t benchIndex = 5 + slot;
    if (starter && benchIndex < teamValue.playerlist.size())
    {
        std::swap(displaced, teamValue.playerlist[benchIndex]);
    }
    teamValue.playerlist.push_back(displaced);
}

namespace
{
// ==================== 名单操作 ====================

// 创建一名全新球员。
player CreateCustomPlayer(int playerId)
{
    player newPlayer{};
    newPlayer.id = playerId;
    // 原框架的赛季字段保持为 0。
    newPlayer.season = 0;
    ConfigurePlayer(newPlayer, true);
    return newPlayer;
}

// 编辑已有球员。
void EditExistingPlayer(std::map<int, player>& playerCatalog,
                        std::map<int, team>& teamCatalog,
                        const std::vector<int>& playableTeamIds)
{
    const int teamId = ReadPlayableTeamId(teamCatalog, playableTeamIds);
    team& teamValue = teamCatalog.at(teamId);
    PrintEditorTeam(teamValue);
    if (teamValue.playerlist.empty())
    {
        std::cout << "这支球队没有可编辑球员。\n";
        return;
    }

    const int selectedNumber = ReadRequiredInteger(
        "请输入要修改的球员序号", 1, static_cast<int>(teamValue.playerlist.size()));
    // 控制台序号从 1 开始，换成从 0 开始的名单下标再定位球员。
    const std::size_t playerIndex = static_cast<std::size_t>(selectedNumber - 1);
    player& playerValue = teamValue.playerlist[playerIndex];

    PrintPlayerCard(playerValue);
    ConfigurePlayer(playerValue, false);
    // 同步更新球员目录中的副本。
    playerCatalog[playerValue.id] = playerValue;
    std::cout << "\n修改完成。\n";
    PrintPlayerCard(playerValue);
}

// 创建球员并加入某支本场参赛球队。
void CreateAndRegisterPlayer(std::map<int, player>& playerCatalog,
                             std::map<int, team>& teamCatalog,
                             const std::vector<int>& playableTeamIds,
                             int playerId)
{
    player newPlayer = CreateCustomPlayer(playerId);
    // 创建后立即显示换算结果，方便玩家确认投篮命中率。
    PrintPlayerCard(newPlayer);

    const int teamId = ReadPlayableTeamId(teamCatalog, playableTeamIds);
    team& teamValue = teamCatalog.at(teamId);
    // 先确定加入球队和轮换角色，再同步修改阵容与全局球员目录。
    const bool starter = ReadYesNo("是否放入首发阵容", true);
    InsertPlayerIntoTeam(teamValue, newPlayer, starter);
    playerCatalog.emplace(newPlayer.id, newPlayer);

    std::cout << newPlayer.name << " 已加入 " << teamValue.name;
    if (starter)
    {
        std::cout << " 的首发阵容。\n";
    }
    else
    {
        std::cout << " 的替补阵容，会在对应位置轮换时登场。\n";
    }
}

// 输出编辑器主菜单。
void PrintEditorMenu()
{
    std::cout << "\n============================================================\n";
    std::cout << " NBA 球员自定义编辑器\n";
    std::cout << "============================================================\n";
    std::cout << "  1. 创建自定义球员\n";
    std::cout << "  2. 修改已有球员\n";
    std::cout << "  3. 查看本场球队名单\n";
    std::cout << "  0. 完成编辑，进入战术选择\n";
}
}

void RunPlayerCustomization(std::map<int, player>& playerCatalog,
                            std::map<int, team>& teamCatalog,
                            const std::vector<int>& playableTeamIds)
{
    // 本场必须至少有一支参赛球队可供选择。
    if (playableTeamIds.empty())
    {
        throw std::invalid_argument("Player editor needs at least one playable team.");
    }

    // 计算当前最大球员 ID，保证新 ID 不会和 CSV 冲突。
    int nextPlayerId = 1;
    for (const auto& entry : playerCatalog)
    {
        nextPlayerId = std::max(nextPlayerId, entry.first + 1);
    }

    // 每做完一次创建或编辑就回到菜单，直到玩家确认完成本场阵容。
    while (true)
    {
        PrintEditorMenu();
        const int choice = ReadRequiredInteger("请选择操作", 0, 3);

        if (choice == 1)
        {
            CreateAndRegisterPlayer(
                playerCatalog, teamCatalog, playableTeamIds, nextPlayerId);
            // 创建成功后递增 ID，避免下一名球员重复。
            ++nextPlayerId;
        }
        else if (choice == 2)
        {
            EditExistingPlayer(playerCatalog, teamCatalog, playableTeamIds);
        }
        else if (choice == 3)
        {
            for (int teamId : playableTeamIds)
            {
                PrintEditorTeam(teamCatalog.at(teamId));
            }
        }
        else
        {
            std::cout << "\n球员编辑完成，请为双方选择战术。\n";
            return;
        }
    }
}
