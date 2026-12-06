#include "ability.h"
#include "team.h"

#include <algorithm>
#include <cmath>

// ==================== 历史赛季能力换算 ====================
AbilityProfile MakeAbilityProfile(const ShootingSeason& shooting, const AbilitySeason& data)
{
    int position = 4;  // 没列到的是中锋
    if (shooting.position == "PG") position = 0;
    else if (shooting.position == "SG") position = 1;
    else if (shooting.position == "SF") position = 2;
    else if (shooting.position == "PF") position = 3;
    const bool big = position >= 3;
    const bool center = position == 4;
    const double minutes = shooting.seconds / 60.0;
    // 评分换算至少使用 1 分钟作分母，避免极小样本把每 36 分钟的计数放大过多。
    const double ratingMinutes = std::max(1.0, minutes);

    // 每项能力按每 36 分钟换算，再限制在 25–99。
    // 早年没有记录的项目使用下方按位置设置的参考值。例如缺失盖帽的中锋按每 36 分钟 1.5 次估算。
    const auto per36 = [ratingMinutes](int count, double prior)
    {
        if (count < 0)
        {
            return prior;
        }
        else
        {
            return count / ratingMinutes * 36.0;
        }
    };
    const auto makeRating = [](double value)
    {
        const int rating = static_cast<int>(std::round(std::clamp(value, 25.0, 99.0)));
        return AbilityRating{rating, rating};
    };
    // 控卫通常承担更多组织，缺少助攻数据时给控卫更高的每 36 分钟参考值。
    double astPrior;
    if (position == 0)
    {
        astPrior = 5.7;
    }
    else if (center)
    {
        astPrior = 2.5;
    }
    else
    {
        astPrior = 3.0;
    }

    // 中锋也属于 big，所以优先判断 center。
    double orbPrior;
    double drbPrior;
    if (center)
    {
        orbPrior = 3.0;
        drbPrior = 7.0;
    }
    else if (big)
    {
        orbPrior = 2.0;
        drbPrior = 6.0;
    }
    else
    {
        orbPrior = 1.0;
        drbPrior = 4.0;
    }

    double blkPrior;
    double fgaPrior;
    if (center)
    {
        blkPrior = 1.5;
        fgaPrior = 12.0;
    }
    else
    {
        blkPrior = 0.5;
        fgaPrior = 14.0;
    }

    const double ast = per36(data.ast, astPrior);
    const double orb = per36(data.orb, orbPrior);
    const double drb = per36(data.drb, drbPrior);
    const double stl = per36(data.stl, 1.15);
    const double blk = per36(data.blk, blkPrior);
    const double tov = per36(data.tov, 2.2);

    // 选人权重额外混入 36 分钟的位置参考样本。计数为 0 的球员仍有少量参与机会，
    // 历史数据没记录的项目则直接使用位置参考值，不把缺失当成真实的零。
    const auto baseRate = [minutes](int count, double prior)
    {
        if (count < 0)
        {
            return prior;
        }
        else
        {
            return (count + prior) / (minutes + 36.0) * 36.0;
        }
    };
    // 大前锋和中锋使用同一组位置修正。
    int handleAdjustment;  // 计入控球评分的位置修正值。
    int perimeterAdjustment;  // 计入外线防守评分的位置修正值。
    int interiorAdjustment;  // 计入内线防守评分的位置修正值。
    int speedRating;  // 该位置的初始速度评分。
    int strengthRating;  // 该位置的初始力量评分。
    if (big)
    {
        handleAdjustment = -5;
        perimeterAdjustment = -5;
        interiorAdjustment = 5;
        speedRating = 66;
        strengthRating = 83;
    }
    else
    {
        handleAdjustment = 7;
        perimeterAdjustment = 5;
        interiorAdjustment = -2;
        speedRating = 80;
        strengthRating = 65;
    }

    // 用每 36 分钟的数据生成评分。评分和回合抽人的权重分别保存，便于以后改变能力而保留历史基准。
    AbilityProfile result{};
    result.position = position;
    result.creation = makeRating(40 + per36(shooting.fga, 0) * 2.0);
    result.handle = makeRating(58 + ast * 3 - tov * 2 + handleAdjustment);
    result.pass = makeRating(45 + ast * 5.2);
    result.draw = makeRating(48 + per36(shooting.fta, 0) * 5);
    result.oreb = makeRating(40 + orb * 12);
    result.dreb = makeRating(40 + drb * 7);
    result.perimeter = makeRating(60 + stl * 10 + perimeterAdjustment);
    result.interior = makeRating(48 + blk * 13 + drb * 2 + interiorAdjustment);
    result.steal = makeRating(43 + stl * 23);
    result.block = makeRating(40 + blk * 23);
    result.speed = makeRating(speedRating);
    result.strength = makeRating(strengthRating);
    // 用场均分钟估计体能。场均出场超过 32 分钟后，继续增加分钟也不会抬高这个体能评分。
    result.stamina = makeRating(66 + std::min(32.0, ratingMinutes / data.games) * 0.65);
    result.baseRates = {
        baseRate(shooting.fga, fgaPrior), baseRate(shooting.fta, 3.5),
        baseRate(data.ast, astPrior), baseRate(data.orb, orbPrior), baseRate(data.drb, drbPrior),
        baseRate(data.stl, 1.15), baseRate(data.blk, blkPrior), baseRate(data.tov, 2.2)
    };
    return result;
}

// ==================== 回合权重与概率 ====================
EventRates EffectiveRates(const AbilityProfile& ability)
{
    // 把能力变化变成事件倍数。能力差为零时，倍数为 1，
    // 保留该赛季的事件水平。例如控球提高会降低失误率，力量提高会增加两类篮板权重。
    EventRates rates = ability.baseRates;
    rates.fga *= std::exp(0.014 * ability.creation.Change() + 0.003 * ability.speed.Change());
    rates.fta *= std::exp(0.028 * ability.draw.Change());
    rates.tov *= std::exp(-0.023 * ability.handle.Change() - 0.006 * ability.pass.Change());
    rates.ast *= std::exp(0.026 * ability.pass.Change());
    rates.orb *= std::exp(0.025 * ability.oreb.Change() + 0.004 * ability.strength.Change());
    rates.drb *= std::exp(0.023 * ability.dreb.Change() + 0.004 * ability.strength.Change());
    rates.stl *= std::exp(0.027 * ability.steal.Change() + 0.005 * ability.speed.Change());
    rates.blk *= std::exp(0.027 * ability.block.Change() + 0.008 * ability.interior.Change());
    return rates;
}

double AdjustProbability(double probability, double logOddsChange)
{
    // 先把基准概率远离 0 和 1，避免计算对数胜算时出现除零或对零取对数。
    const double base = std::clamp(probability, 0.001, 0.999);
    const double logOdds = std::log(base / (1.0 - base));
    // 把叠加修正后的对数胜算转换回 0 到 1 的概率。
    return 1.0 / (1.0 + std::exp(-(logOdds + logOddsChange)));
}
