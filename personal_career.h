#pragma once

#include "career.h"

#include <iosfwd>

namespace nba
{
// ==================== 生涯阶段与界面数据 ====================
enum class PersonalCareerStage
{
    // 还没有参赛球员，等待填写新秀姓名和位置。
    CreateRookie,
    // 已经生成新秀资料，等待选择球队邀约。
    ChooseRookieOffer,
    // 签约完成或休赛期结束，可以开始下一季。
    ReadyForSeason,
    // 触发退役考虑，等待玩家选择退役或申请延期。
    DecideRetirement,
    // 已经抽到休赛期事件，等待选择训练方案或跳过。
    ChooseOffseasonEvent,
    // 已经收到换队邀约，等待转队或留在原队。
    ChooseTransferOffer,
    // 玩家结束当前模拟，保留已取得的生涯结果。
    Finished,
    // 球员已经退役，原因由 Retirement() 返回。
    Retired
};

// 事件编号与实现中的事件表顺序对应。
enum class OffseasonEvent { ShootingCamp, DefenseCamp, MentorOffer, InjuryRehab };
// 退役原因区分玩家主动选择、年龄上限和用完延期次数。
enum class RetirementReason { None, PlayerChoice, AgeLimit, NoDeferralsLeft };

// 供界面展示的事件标题及两个选项，跳过是共用的第三种操作。
struct OffseasonEventText
{
    const char* title;
    const char* firstOption;
    const char* secondOption;
};

OffseasonEventText GetOffseasonEventText(OffseasonEvent event);

// 一份邀约记录目标球队 ID 和对方安排的首发或替补角色。
struct ClubOffer
{
    int teamId;
    bool starter;
};

// 签约与累计数据。playerId、teamId 为 0 表示尚未签约。
struct PersonalCareerSummary
{
    int playerId = 0;
    int teamId = 0;
    // 出场和得分累计常规赛数据，冠军数来自季后赛结果。
    int gamesPlayed = 0;
    int points = 0;
    int championships = 0;
    int retirementDeferrals = 0;
};

// 由界面持有一局个人生涯。每次只推进当前阶段，所有方法都立即返回或完成计算后返回。
// 模拟期间由调用者保证只有一个线程访问这个对象。
class PersonalCareerSession
{
public:
    static constexpr int rookieAge = 19;
    static constexpr int maximumPlayingAge = 42;
    static constexpr int maximumRetirementDeferrals = 2;

    PersonalCareerSession(const std::map<int, team>& teams, const std::map<int, player>& players,
                          int rounds, int seed);

    // 界面先看当前阶段，再读取该阶段的邀约、事件或赛季结果。
    PersonalCareerStage Stage() const { return stage_; }
    const CareerState& League() const { return league_; }
    const PersonalCareerSummary& Summary() const { return summary_; }
    const std::vector<ClubOffer>& Offers() const { return offers_; }
    const std::optional<OffseasonEvent>& Event() const { return event_; }
    RetirementReason Retirement() const { return retirement_; }
    const std::optional<CareerSeasonResult>& LastSeason() const { return season_; }
    // 没有打过赛季时返回空指针，否则返回最近一季里个人球员的能力变化。
    const PlayerSeasonChange* LastPlayerChange() const;
    // 签约前为新秀预览，签约后为当前球队名单中的球员。在创建新秀之前为空。
    const player* CurrentPlayer() const;
    bool IsStarter() const;

    // 创建只用于预览的新秀并抽取邀约，签约时才正式进入球队名单。
    void CreateRookie(std::string name, PlayerPosition position);
    void SignWithTeam(int teamId);
    // 结算常规赛、季后赛和成长，再根据退役与休赛期规则更新当前阶段。
    void SimulateNextSeason();
    void DecideRetirement(bool defer);
    // 0 跳过，1 和 2 对应当前事件的两个选项。
    void ChooseOffseasonOption(int choice);
    // nullopt 表示留在原队。
    void DecideTransfer(std::optional<int> teamId);
    // Retire 记录球员退役，Finish 用于结束当前模拟。
    void Retire();
    void Finish();

private:
    void RequireStage(PersonalCareerStage expected) const;
    void BeginOffseason();
    void FindTransferOffers();

    // ==================== 当前一局的内部状态 ====================
    int rounds_;
    // 比赛与休赛期各用一套随机状态，事件抽取次数不会消耗比赛的随机数。
    std::mt19937 leagueRandom_;
    std::mt19937 eventRandom_;
    CareerState league_;
    PersonalCareerSummary summary_;
    PersonalCareerStage stage_ = PersonalCareerStage::CreateRookie;
    RetirementReason retirement_ = RetirementReason::None;
    // 记录上次转队的赛季，用于两次转队之间的冷却期。
    int lastTransferSeason_ = 0;
    // 候选新秀只在等待签约时存在，赛季结果供结算和界面随后查询。
    std::optional<player> rookie_;
    std::optional<CareerSeasonResult> season_;
    std::optional<OffseasonEvent> event_;
    std::vector<ClubOffer> offers_;
};
}

// 控制台入口，负责把读到的选项转换成 PersonalCareerSession 的操作。
void RunPersonalCareer(const std::map<int, team>& teamCatalog,
                       const std::map<int, player>& playerCatalog,
                       int rounds, int seed, std::istream& input, std::ostream& output);
