#include "personal_career.h"
#include "player_editor.h"
#include "score.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <istream>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <utility>

// ==================== 阵容与球队邀约辅助 ====================
namespace
{
using nba::ClubOffer;
using nba::OffseasonEvent;
using nba::PersonalCareerSession;
using nba::PersonalCareerStage;
using nba::RetirementReason;

// 名单前五人为首发，随后五个位置按相同顺序作为对应替补。
constexpr int startingSlots = 5;

int DrawNumber(int first, int last, std::mt19937& engine)
{
    std::uniform_int_distribution<int> draw(first, last);
    return draw(engine);
}

// 转队可能改变阵容下标。用稳定的球员 ID 在当前球队中重新找位置。
std::size_t FindRosterSlot(const team& club, int playerId)
{
    const auto found = std::find_if(club.playerlist.begin(), club.playerlist.end(),
        [playerId](const player& athlete) { return athlete.id == playerId; });
    if (found == club.playerlist.end())
    {
        throw std::logic_error("Personal career player missing from roster.");
    }
    return static_cast<std::size_t>(found - club.playerlist.begin());
}

// 从一整季的休赛期记录中找到个人球员，用于输出成绩和处理退役。
const PlayerSeasonChange& FindSeasonChange(const CareerSeasonResult& season, int playerId)
{
    for (const PlayerSeasonChange& change : season.offseason)
    {
        if (change.playerId == playerId) return change;
    }
    throw std::logic_error("Personal career player missing from season results.");
}

// 不重复抽同一支队。新秀至少有一份首发邀约。
std::vector<ClubOffer> MakeOffers(const CareerState& career, const player& athlete,
                                 int currentTeam, int offerCount, std::mt19937& engine)
{
    // 转队时排除当前球队。新秀未签约，currentTeam 为 0。
    std::vector<int> availableTeams;
    for (const auto& entry : career.teams)
    {
        if (entry.first != currentTeam) availableTeams.push_back(entry.first);
    }

    std::vector<ClubOffer> offers;
    const int position = athlete.GetStarterSlot();
    const int rotationSlot = startingSlots + position;
    while (!availableTeams.empty() && static_cast<int>(offers.size()) < offerCount)
    {
        const int index = DrawNumber(0, static_cast<int>(availableTeams.size()) - 1, engine);
        const int teamId = availableTeams[index];
        // 每次抽完就移出候选表，避免同一球队发出两份邀约。
        availableTeams.erase(availableTeams.begin() + index);
        const team& club = career.teams.at(teamId);

        // 该位置没有对应替补时给首发邀约。有替补时再按新秀或转队规则安排角色。
        bool starter = true;
        if (rotationSlot < static_cast<int>(club.playerlist.size()))
        {
            if (currentTeam == 0)
            {
                starter = offers.empty();
                if (offers.size() == 2) starter = DrawNumber(0, 1, engine) == 1;
            }
            else
            {
                // 对比目标球队同位置首发。加入少量随机波动，模拟不同球队对同一球员的判断差异。
                const int competingRating = club.playerlist[position].GetOverallRating();
                starter = athlete.GetOverallRating() + DrawNumber(-5, 5, engine) >= competingRating;
            }
        }
        offers.push_back({teamId, starter});
    }
    return offers;
}

// 只接受本次确实发出的邀约，避免直接签约到候选表之外的球队。
ClubOffer FindOffer(const std::vector<ClubOffer>& offers, int teamId)
{
    const auto found = std::find_if(offers.begin(), offers.end(),
        [teamId](const ClubOffer& offer) { return offer.teamId == teamId; });
    if (found == offers.end())
    {
        throw std::invalid_argument("所选球队没有提供这次邀约。");
    }
    return *found;
}

int SeasonPoints(const SeasonStats& stats)
{
    return CalculatePoints(stats.totals.two_p, stats.totals.three_p, stats.totals.ft);
}

// ==================== 休赛期事件表 ====================
// 一条变更指向球员对象的一项整数能力，空指针表示该选项没有第三项变更。
struct RatingChange
{
    int player::* rating = nullptr;
    int points = 0;
};

struct EventOption
{
    const char* label;
    std::array<RatingChange, 3> changes;
};

struct EventDetails
{
    const char* title;
    std::array<EventOption, 2> options;
};

const EventDetails& DescribeEvent(OffseasonEvent event)
{
    // 表的顺序与 OffseasonEvent 的枚举值对应，选项文案和实际数值放在一起。
    static constexpr std::array<EventDetails, 4> events{{
        {"投篮教练邀约", {{
            {"强化三分（三分 +4，体能 -2）", {{ {&player::three_point_shot, 4}, {&player::stamina, -2} }}},
            {"均衡投篮（中投 +2，罚球 +2）", {{ {&player::mid_range_shot, 2}, {&player::free_throw_shot, 2} }}}
        }}},
        {"防守训练营", {{
            {"对抗训练（外防 +4，篮板 +3，体能 -2）", {{ {&player::perimeter_defense, 4}, {&player::rebound_ability, 3}, {&player::stamina, -2} }}},
            {"脚步训练（外防 +2，体能 +2）", {{ {&player::perimeter_defense, 2}, {&player::stamina, 2} }}}
        }}},
        {"老将邀请加入休赛期训练", {{
            {"学习组织（控球 +4，中投 +1）", {{ {&player::ball_handling, 4}, {&player::mid_range_shot, 1} }}},
            {"学习攻筐（近篮 +3，罚球 +2）", {{ {&player::close_shot, 3}, {&player::free_throw_shot, 2} }}}
        }}},
        {"伤后康复方案", {{
            {"完整康复（体能 +4，外防 +1）", {{ {&player::stamina, 4}, {&player::perimeter_defense, 1} }}},
            {"提前恢复球场训练（控球 +3，体能 -2）", {{ {&player::ball_handling, 3}, {&player::stamina, -2} }}}
        }}}
    }};
    return events.at(static_cast<std::size_t>(event));
}
}

// ==================== 个人生涯状态推进 ====================
namespace nba
{
OffseasonEventText GetOffseasonEventText(OffseasonEvent event)
{
    const auto& details = DescribeEvent(event);
    return {details.title, details.options[0].label, details.options[1].label};
}

// 各自初始化联盟和事件随机引擎。同一输入种子与操作顺序可以复现模拟。
PersonalCareerSession::PersonalCareerSession(const std::map<int, team>& teams,
        const std::map<int, player>& players, int rounds, int seed)
    : rounds_(rounds), leagueRandom_(seed), eventRandom_(static_cast<unsigned int>(seed) + 1u),
      league_(MakeCareer(teams, players, leagueRandom_))
{
    if (rounds <= 0 || teams.size() < 2)
    {
        throw std::invalid_argument("个人生涯至少需要两支球队和一个比赛回合。");
    }
    for (const auto& [id, club] : teams)
    {
        if (id <= 0 || club.playerlist.size() < startingSlots)
        {
            throw std::invalid_argument("个人生涯需要正数球队 ID，且每队至少五名球员。");
        }
    }
}

// 操作必须与当前阶段匹配。例如还在等待签约时不能开始赛季。
void PersonalCareerSession::RequireStage(PersonalCareerStage expected) const
{
    if (stage_ != expected)
    {
        throw std::logic_error("当前生涯阶段不能执行此操作。");
    }
}

// 签约前指向预览对象，签约后从当前球队名单里找实际参赛者。
const player* PersonalCareerSession::CurrentPlayer() const
{
    if (rookie_) return &*rookie_;
    if (summary_.playerId == 0) return nullptr;
    const auto& club = league_.teams.at(summary_.teamId);
    return &club.playerlist[FindRosterSlot(club, summary_.playerId)];
}

bool PersonalCareerSession::IsStarter() const
{
    if (summary_.playerId == 0) return false;
    return FindRosterSlot(league_.teams.at(summary_.teamId), summary_.playerId) < startingSlots;
}

const PlayerSeasonChange* PersonalCareerSession::LastPlayerChange() const
{
    return season_ ? &FindSeasonChange(*season_, summary_.playerId) : nullptr;
}

void PersonalCareerSession::CreateRookie(std::string name, PlayerPosition position)
{
    RequireStage(PersonalCareerStage::CreateRookie);
    if (position < PlayerPosition::PointGuard || position > PlayerPosition::Center)
    {
        throw std::invalid_argument("请选择有效的新秀位置。");
    }
    // 先在随机状态的副本上生成新秀和邀约。准备完成后一起更新生涯状态。
    auto random = eventRandom_;
    player athlete = MakeCareerRookie(league_.nextPlayerId, static_cast<int>(position), random);
    athlete.name = name.empty() ? "我的球员" : std::move(name);
    auto offers = MakeOffers(league_, athlete, 0, 3, random);
    rookie_ = std::move(athlete);
    offers_ = std::move(offers);
    eventRandom_ = random;
    stage_ = PersonalCareerStage::ChooseRookieOffer;
}

void PersonalCareerSession::SignWithTeam(int teamId)
{
    RequireStage(PersonalCareerStage::ChooseRookieOffer);
    // 先验证球队确实提供过邀约，再在阵容副本中排好角色。
    const auto offer = FindOffer(offers_, teamId);
    auto& club = league_.teams.at(teamId);
    team updated = club;
    InsertPlayerIntoTeam(updated, *rookie_, offer.starter);

    auto random = eventRandom_;
    // 签约时为个人球员生成一次退役年龄与最低能力门槛，后续每季沿用。
    const PlayerCareer status{rookieAge, DrawNumber(35, 40, random), DrawNumber(48, 57, random)};
    league_.players.emplace(rookie_->id, status);
    club = std::move(updated);
    summary_.playerId = rookie_->id;
    summary_.teamId = teamId;
    eventRandom_ = random;
    // 签约后球员编号才正式占用。清理预览和未选邀约，进入可开赛阶段。
    ++league_.nextPlayerId;
    rookie_.reset();
    offers_.clear();
    stage_ = PersonalCareerStage::ReadyForSeason;
}

void PersonalCareerSession::SimulateNextSeason()
{
    RequireStage(PersonalCareerStage::ReadyForSeason);

    // 用联盟和随机引擎的副本计算整季。比赛成功返回后再提交新状态。
    auto nextLeague = league_;
    auto nextRandom = leagueRandom_;
    auto result = SimulateCareerSeason(nextLeague, rounds_, nextRandom, summary_.playerId);
    const auto& change = FindSeasonChange(result, summary_.playerId);
    const auto& stats = result.regularSeason.playerStats.at(summary_.playerId);
    // 个人累计只加常规赛出场与得分。冠军按赛季冠军是否为本人球队另计。
    summary_.gamesPlayed += stats.gamesPlayed;
    summary_.points += SeasonPoints(stats);
    if (result.playoffs.championTeamId == summary_.teamId) ++summary_.championships;

    // 年龄上限优先触发强制退役。普通退役门槛允许在剩余次数内延期。
    const bool reachedAgeLimit = change.age >= maximumPlayingAge;
    const bool consideringRetirement = change.ageRetirement || change.abilityRetirement;
    season_ = std::move(result);
    league_ = std::move(nextLeague);
    leagueRandom_ = nextRandom;
    if (reachedAgeLimit)
    {
        retirement_ = RetirementReason::AgeLimit;
        stage_ = PersonalCareerStage::Retired;
    }
    else if (consideringRetirement && summary_.retirementDeferrals >= maximumRetirementDeferrals)
    {
        retirement_ = RetirementReason::NoDeferralsLeft;
        stage_ = PersonalCareerStage::Retired;
    }
    else if (consideringRetirement)
    {
        stage_ = PersonalCareerStage::DecideRetirement;
    }
    else
    {
        BeginOffseason();
    }
}

void PersonalCareerSession::DecideRetirement(bool defer)
{
    RequireStage(PersonalCareerStage::DecideRetirement);
    if (!defer)
    {
        retirement_ = RetirementReason::PlayerChoice;
        stage_ = PersonalCareerStage::Retired;
        return;
    }
    ++summary_.retirementDeferrals;
    BeginOffseason();
}

void PersonalCareerSession::BeginOffseason()
{
    const int injuryLevel = LastPlayerChange()->injuryLevel;
    // 同一个随机数最多选出一种事件。受伤时优先判断康复事件，随后依次检查其余三种训练邀约。
    const int roll = DrawNumber(1, 100, eventRandom_);
    if (injuryLevel > 0 && roll <= 40) event_ = OffseasonEvent::InjuryRehab;
    else if (roll <= 20) event_ = OffseasonEvent::ShootingCamp;
    else if (roll <= 45) event_ = OffseasonEvent::DefenseCamp;
    else if (roll <= 65) event_ = OffseasonEvent::MentorOffer;

    if (event_)
    {
        stage_ = PersonalCareerStage::ChooseOffseasonEvent;
        return;
    }
    FindTransferOffers();
}

void PersonalCareerSession::ChooseOffseasonOption(int choice)
{
    RequireStage(PersonalCareerStage::ChooseOffseasonEvent);
    if (choice < 0 || choice > 2)
    {
        throw std::invalid_argument("休赛期事件只能选择跳过、选项 1 或选项 2。");
    }
    if (choice != 0)
    {
        auto& club = league_.teams.at(summary_.teamId);
        auto& athlete = club.playerlist[FindRosterSlot(club, summary_.playerId)];
        player updated = athlete;
        for (const auto& change : DescribeEvent(*event_).options[choice - 1].changes)
        {
            if (change.rating)
            {
                // 通过成员指针找到选项对应的能力，把增减限制在 0 到 99 之间。
                int& rating = updated.*change.rating;
                rating = std::clamp(rating + change.points, 0, 99);
            }
        }
        // 将表单属性变化同步到下一季实际使用的投篮与回合档案。
        ApplyCareerRatingChanges(updated, athlete);
        athlete = std::move(updated);
    }
    event_.reset();
    FindTransferOffers();
}

void PersonalCareerSession::FindTransferOffers()
{
    stage_ = PersonalCareerStage::ReadyForSeason;
    // 签约后首季和刚转队后的下一季没有转队邀约。
    if (season_->year - lastTransferSeason_ < 2) return;
    const auto& stats = season_->regularSeason.playerStats.at(summary_.playerId);
    // 以 32% 为起点，场均至少 18 分或当前是替补都会增加收到邀约的可能。
    int offerChance = 32;
    if (stats.gamesPlayed > 0 && SeasonPoints(stats) >= 18 * stats.gamesPlayed) offerChance += 15;
    if (!IsStarter()) offerChance += 12;
    if (DrawNumber(1, 100, eventRandom_) > offerChance) return;

    offers_ = MakeOffers(league_, *CurrentPlayer(), summary_.teamId, 2, eventRandom_);
    if (!offers_.empty()) stage_ = PersonalCareerStage::ChooseTransferOffer;
}

void PersonalCareerSession::DecideTransfer(std::optional<int> teamId)
{
    RequireStage(PersonalCareerStage::ChooseTransferOffer);
    if (teamId)
    {
        const auto offer = FindOffer(offers_, *teamId);
        auto& current = league_.teams.at(summary_.teamId);
        auto& destination = league_.teams.at(*teamId);
        auto& athlete = current.playerlist[FindRosterSlot(current, summary_.playerId)];
        // 目标下标由球员位置和邀约角色决定。对调两队球员，双方名单人数及球员 ID 都保留。
        const int slot = athlete.GetStarterSlot() + (offer.starter ? 0 : startingSlots);
        std::swap(athlete, destination.playerlist.at(slot));
        summary_.teamId = *teamId;
        lastTransferSeason_ = season_->year;
    }
    offers_.clear();
    stage_ = PersonalCareerStage::ReadyForSeason;
}

void PersonalCareerSession::Retire()
{
    RequireStage(PersonalCareerStage::ReadyForSeason);
    retirement_ = RetirementReason::PlayerChoice;
    stage_ = PersonalCareerStage::Retired;
}

// 结束模拟时清理还没处理的选项，供界面展示结束状态。
void PersonalCareerSession::Finish()
{
    if (stage_ == PersonalCareerStage::Retired) return;
    offers_.clear();
    event_.reset();
    stage_ = PersonalCareerStage::Finished;
}
}

namespace
{
// ==================== 控制台交互 ====================
// 读取允许范围内的完整整数。输入结束时返回 -1，上层据此结束当前流程。
int ReadChoice(std::istream& input, std::ostream& output, int first, int last)
{
    while (true)
    {
        output << "你的选择（" << first << "-" << last << "）\n" << std::flush;
        std::string line;
        if (!std::getline(input, line)) return -1;

        std::istringstream tokens(line);
        int choice = 0;
        char extra = '\0';
        if (tokens >> choice)
        {
            if (!(tokens >> extra) && choice >= first && choice <= last)
            {
                return choice;
            }
        }
        output << "请输入范围内的一个完整编号。\n";
    }
}

const char* RoleName(bool starter)
{
    return starter ? "首发" : "替补轮换";
}

// 签约邀约只显示角色。换队邀约还会附上目标球队刚结束一季的战绩。
void PrintOffers(const PersonalCareerSession& session, const SeasonResult* season, std::ostream& output)
{
    int number = 1;
    for (const auto& offer : session.Offers())
    {
        output << "  " << number++ << ". " << session.League().teams.at(offer.teamId).name
               << " | " << RoleName(offer.starter);
        if (season)
        {
            const auto& record = season->teamStats.at(offer.teamId);
            output << " | 上季 " << record.wins << " 胜 " << record.losses << " 负";
        }
        output << '\n';
    }
}

void PrintRatings(const player& athlete, std::ostream& output)
{
    output << "当前属性 | 近篮 " << athlete.close_shot << " | 中投 " << athlete.mid_range_shot
           << " | 三分 " << athlete.three_point_shot << " | 罚球 " << athlete.free_throw_shot
           << " | 控球 " << athlete.ball_handling << " | 外防 " << athlete.perimeter_defense
           << " | 篮板 " << athlete.rebound_ability << " | 体能 " << athlete.stamina << '\n';
}

// 使用结算时的球员与球队记录输出，休赛期选择在打印之后再处理。
void PrintPersonalSeason(const PersonalCareerSession& session, std::ostream& output)
{
    const auto& season = *session.LastSeason();
    const auto& change = *session.LastPlayerChange();
    const auto& career = session.League();
    const int teamId = session.Summary().teamId;
    const auto& stats = season.regularSeason.playerStats.at(session.Summary().playerId);
    const auto& standing = season.regularSeason.teamStats.at(teamId);
    const int points = SeasonPoints(stats);

    output << "第 " << season.year << " 季结果 | " << career.teams.at(teamId).name
           << " | " << standing.wins << " 胜 " << standing.losses << " 负"
           << " | 出场 " << stats.gamesPlayed << " | 得分 " << points;
    if (stats.gamesPlayed > 0)
    {
        const auto flags = output.flags();
        // 暂时将场均数据显示为一位小数，输出后恢复调用者原先的格式。
        const auto precision = output.precision();
        output << std::fixed << std::setprecision(1)
               << " | 场均 " << static_cast<double>(points) / stats.gamesPlayed
               << " 分 | 场均 " << stats.totals.minutes / stats.gamesPlayed << " 分钟";
        output.flags(flags);
        output.precision(precision);
    }
    output << "\n综合能力 " << change.ratingBefore << " -> " << change.ratingAfter
           << " | 年龄影响 " << change.ageEffect << " | 表现影响 " << change.performanceEffect
           << " | 伤病等级 " << change.injuryLevel << '\n';
    output << "联盟冠军 " << career.teams.at(season.playoffs.championTeamId).name << '\n';
}

bool SignRookie(PersonalCareerSession& session, std::istream& input, std::ostream& output)
{
    output << "输入球员姓名（回车使用默认姓名）\n" << std::flush;
    std::string name;
    if (!std::getline(input, name)) return false;
    output << "选择位置\n"
           << "  1. 控球后卫  2. 得分后卫  3. 小前锋  4. 大前锋  5. 中锋\n";
    const int position = ReadChoice(input, output, 1, startingSlots);
    if (position < 0) return false;

    // 将控制台的 1 至 5 转为引擎约定的 0 至 4 的位置编号。
    session.CreateRookie(std::move(name), static_cast<PlayerPosition>(position - 1));
    const auto& athlete = *session.CurrentPlayer();
    output << "\n新秀邀约 | " << athlete.name << " | " << PersonalCareerSession::rookieAge
           << " 岁 | 综合 " << athlete.GetOverallRating() << '\n';
    PrintOffers(session, nullptr, output);
    output << "  0. 结束本次生涯\n";
    const int choice = ReadChoice(input, output, 0, static_cast<int>(session.Offers().size()));
    if (choice <= 0) return false;

    const auto offer = session.Offers()[choice - 1];
    session.SignWithTeam(offer.teamId);
    output << session.CurrentPlayer()->name << " 已签约 " << session.League().teams.at(offer.teamId).name
           << " | " << RoleName(offer.starter) << '\n';
    return true;
}

// 按生涯状态输出强制退役原因，或把正式退役和延期选择交回引擎处理。
bool ReadRetirement(PersonalCareerSession& session, std::istream& input, std::ostream& output)
{
    constexpr int maxDeferrals = PersonalCareerSession::maximumRetirementDeferrals;
    if (session.Retirement() == RetirementReason::AgeLimit)
    {
        output << "强制退役：已达到 " << PersonalCareerSession::maximumPlayingAge << " 岁的出赛上限。\n";
        return false;
    }
    if (session.Retirement() == RetirementReason::NoDeferralsLeft)
    {
        output << "强制退役：已用完 " << maxDeferrals << " 次延期。\n";
        return false;
    }
    if (session.Stage() != PersonalCareerStage::DecideRetirement) return true;

    const auto& change = *session.LastPlayerChange();
    output << "退役选择";
    if (change.ageRetirement) output << " | 已达到本人的退役考虑年龄";
    if (change.abilityRetirement) output << " | 综合能力低于续约门槛";
    output << " | 剩余延期 " << maxDeferrals - session.Summary().retirementDeferrals << " 次\n"
           << "  0. 正式退役\n"
           << "  1. 延期一年，尝试再打一季\n";
    const int choice = ReadChoice(input, output, 0, 1);
    if (choice < 0) return false;
    session.DecideRetirement(choice == 1);
    if (choice == 0)
    {
        output << "已选择正式退役。\n";
        return false;
    }
    output << "已接受一年延期 | 已用 " << session.Summary().retirementDeferrals
           << "/" << maxDeferrals << " 次\n";
    return true;
}

// 按顺序处理训练事件与换队邀约。上一项的选择可能改变下一项是否出现。
bool ReadOffseason(PersonalCareerSession& session, std::istream& input, std::ostream& output)
{
    if (session.Stage() == PersonalCareerStage::ChooseOffseasonEvent)
    {
        const auto event = nba::GetOffseasonEventText(*session.Event());
        output << "随机事件：" << event.title << '\n'
               << "  1. " << event.firstOption << '\n'
               << "  2. " << event.secondOption << '\n'
               << "  0. 跳过\n";
        const int choice = ReadChoice(input, output, 0, 2);
        if (choice < 0) return false;
        session.ChooseOffseasonOption(choice);
        if (choice > 0) PrintRatings(*session.CurrentPlayer(), output);
    }
    if (session.Stage() != PersonalCareerStage::ChooseTransferOffer) return true;

    const auto& clubs = session.League().teams;
    const auto& current = clubs.at(session.Summary().teamId);
    output << "随机事件：换队邀约 | 当前效力 " << current.name
           << " | " << RoleName(session.IsStarter()) << '\n';
    PrintOffers(session, &session.LastSeason()->regularSeason, output);
    output << "  0. 留在当前球队\n";
    const int choice = ReadChoice(input, output, 0, static_cast<int>(session.Offers().size()));
    if (choice < 0) return false;
    if (choice == 0)
    {
        session.DecideTransfer(std::nullopt);
        output << "已决定留在 " << current.name << '\n';
        return true;
    }
    const auto offer = session.Offers()[choice - 1];
    session.DecideTransfer(offer.teamId);
    output << "已从 " << current.name << " 转队至 " << clubs.at(offer.teamId).name
           << " | " << RoleName(offer.starter) << '\n';
    return true;
}
}

// 控制台只负责读写，签约、比赛和各种赛季状态由同一个会话对象推进。
void RunPersonalCareer(const std::map<int, team>& teamCatalog,
                       const std::map<int, player>& playerCatalog,
                       int rounds, int seed, std::istream& input, std::ostream& output)
{
    PersonalCareerSession session(teamCatalog, playerCatalog, rounds, seed);
    output << "\n=== 个人生涯 | 随机种子 " << seed << " ===\n";
    if (!SignRookie(session, input, output)) return;

    while (true)
    {
        const auto& league = session.League();
        const auto& summary = session.Summary();
        output << "\n第 " << league.seasonsPlayed + 1 << " 季开赛 | "
               << league.players.at(summary.playerId).age << " 岁 | "
               << league.teams.at(summary.teamId).name << " | " << RoleName(session.IsStarter())
               << "\n" << std::flush;

        // 先输出这一季结果，再轮到玩家处理退役、训练与转队。
        session.SimulateNextSeason();
        PrintPersonalSeason(session, output);
        if (!ReadRetirement(session, input, output) || !ReadOffseason(session, input, output)) break;

        output << "下一步\n"
               << "  1. 继续下一季\n"
               << "  2. 主动退役\n"
               << "  0. 结束本次模拟\n";
        const int choice = ReadChoice(input, output, 0, 2);
        if (choice == 2)
        {
            session.Retire();
            output << "已选择主动退役。\n";
        }
        if (choice != 1) break;
    }

    if (session.Stage() == PersonalCareerStage::Retired) output << "\n退役总结";
    else output << "\n本次生涯总结";
    const auto& summary = session.Summary();
    output << " | " << session.League().seasonsPlayed << " 季 | 出场 " << summary.gamesPlayed
           << " | 总得分 " << summary.points << " | 冠军 " << summary.championships << '\n';
}
