#pragma once

#include <iosfwd>
#include <string>

class team;  // team.h 会包含本文件，这里先声明 team，供下面的交互函数使用。

// ==================== 战术数据模型 ====================

// 进攻战术。Balanced 是基准，其余三种改变出手分布和回合走向。
enum class OffenseTactic { Balanced, Inside, Outside, Star };

// 防守战术。Normal 是基准，其余三种在得到好处的同时都带有代价。
enum class DefenseTactic { Normal, Press, Paint, Perimeter };

// 每支球队一套进攻和防守战术，默认使用均衡进攻和常规防守。
struct Tactics
{
    OffenseTactic offense = OffenseTactic::Balanced;
    DefenseTactic defense = DefenseTactic::Normal;
};

// 一条战术对单个回合的影响。倍数 1.0、修正 0.0 表示没有变化。
// 进攻表和防守表共用这个结构，CombineTactics 负责把两边的数值叠成一个回合的实际影响。
struct TacticEffect
{
    double threePointWeight = 1.0;  // 三分出手权重的倍数，与两分权重合计后再换算成占比。
    double shotBias = 0.0;     // 出手位置的倾斜：正数偏向内线，负数偏向外线，0 不产生影响。
    double shotPower = 1.15;   // 出手集中度，越大越集中在出手最多的球员身上。1.15 是引擎原值。
    double turnover = 1.0;     // 失误概率的倍数。
    double steal = 1.0;        // 一次失误被抢断的概率倍数。
    double foul = 1.0;         // 防守犯规概率的倍数。
    double rebound = 1.0;      // 篮板强度倍数：进攻表写前场篮板，防守表写后场篮板。
    double twoPoint = 0.0;     // 两分球的对数胜算修正：进攻表为正更容易命中，防守表为正更难命中。
    double threePoint = 0.0;   // 三分球的对数胜算修正，含义同 twoPoint。
    double assist = 1.0;       // 助攻概率的倍数。
};

// ==================== 对外接口 ====================

// 叠加进攻方和防守方的战术，得到进攻方这一回合的实际影响。返回值里修正为正表示进攻方更容易命中。
// 返回的效果可供这一进攻方向的整个比赛复用。攻守对调时应重新传入对应的两套战术。
TacticEffect CombineTactics(OffenseTactic offense, DefenseTactic defense);

// 战术的中文名称，供菜单和赛前输出使用。
std::string OffenseTacticName(OffenseTactic tactic);
std::string DefenseTacticName(DefenseTactic tactic);

// 输出一支球队本场使用的战术。
void PrintTactics(const team& club, std::ostream& output);

// 控制台交互：为 club 依次选择进攻和防守战术，结果直接写进 club.tactics。
void ChooseTactics(team& club);
