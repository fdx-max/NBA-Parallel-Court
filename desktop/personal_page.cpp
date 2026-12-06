#include "personal_page.h"

#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
const QStringList historyHeaders{QStringLiteral("赛季"), QStringLiteral("球队"), QStringLiteral("战绩"),
                                 QStringLiteral("年龄"), QStringLiteral("出场"), QStringLiteral("总得分"),
                                 QStringLiteral("场均得分"), QStringLiteral("场均分钟"), QStringLiteral("评分变化"),
                                 QStringLiteral("冠军")};
const QStringList seasonStatHeaders{QStringLiteral("项目"), QStringLiteral("数值")};
const QStringList teamHeaders{QStringLiteral("角色"), QStringLiteral("位置"), QStringLiteral("姓名"),
                              QStringLiteral("综合"), QStringLiteral("近篮"), QStringLiteral("中投"),
                              QStringLiteral("三分"), QStringLiteral("罚球"), QStringLiteral("控球"),
                              QStringLiteral("外防"), QStringLiteral("篮板"), QStringLiteral("体能")};
const QStringList standingsHeaders{QStringLiteral("排名"), QStringLiteral("球队"), QStringLiteral("胜"),
                                   QStringLiteral("负"), QStringLiteral("胜率%"), QStringLiteral("场均得分"),
                                   QStringLiteral("场均失分"), QStringLiteral("净胜分"),
                                   QStringLiteral("总得分"), QStringLiteral("总失分")};
const QStringList seriesHeaders{QStringLiteral("轮次"), QStringLiteral("高种子"), QStringLiteral("低种子"),
                                QStringLiteral("大比分"), QStringLiteral("晋级"), QStringLiteral("逐场比分")};
const QStringList seriesGameHeaders{QStringLiteral("场次"), QStringLiteral("主队"), QStringLiteral("比分"),
                                    QStringLiteral("客队")};

QString roleName(bool starter)
{
    return starter ? QStringLiteral("首发") : QStringLiteral("替补轮换");
}

QString injuryText(int level)
{
    switch (level)
    {
    case 1: return QStringLiteral("轻伤");
    case 2: return QStringLiteral("中伤");
    case 3: return QStringLiteral("重伤");
    default: return QStringLiteral("无");
    }
}
}

PersonalPage::PersonalPage(AppContext& context, QWidget* parent) : QWidget(parent), context_(context)
{
    setObjectName(QStringLiteral("PageRoot"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("个人生涯"));
    title->setObjectName(QStringLiteral("PageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch();
    root->addLayout(titleRow);

    root->addWidget(buildControlCard());

    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    body->addWidget(buildProfileCard(), 4);
    body->addWidget(buildTabs(), 7);
    root->addLayout(body, 1);

    connect(&context_, &AppContext::dataChanged, this, &PersonalPage::reloadFromData);
    connect(&context_, &AppContext::busyChanged, this, &PersonalPage::setBusy);

    reloadFromData();
    setBusy(context_.busy());
}

// ==================== 界面搭建 ====================
QWidget* PersonalPage::buildControlCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto* row = new QHBoxLayout;
    auto* roundsLabel = new QLabel(QStringLiteral("每场回合数"));
    roundsSpin_ = new QSpinBox;
    roundsSpin_->setRange(1, 2000);
    roundsSpin_->setValue(nba::defaultRounds);
    auto* seedLabel = new QLabel(QStringLiteral("随机种子"));
    seedSpin_ = new QSpinBox;
    seedSpin_->setRange(0, 999999999);
    seedSpin_->setValue(2024);
    startButton_ = new QPushButton(QStringLiteral("开始新生涯"));
    startButton_->setProperty("primary", true);

    row->addWidget(roundsLabel);
    row->addWidget(roundsSpin_);
    row->addSpacing(10);
    row->addWidget(seedLabel);
    row->addWidget(seedSpin_);
    row->addSpacing(16);
    row->addWidget(startButton_);
    row->addStretch();
    layout->addLayout(row);

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName(QStringLiteral("Muted"));
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    connect(startButton_, &QPushButton::clicked, this, &PersonalPage::startCareer);
    return card;
}

QWidget* PersonalPage::buildProfileCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto* heading = new QLabel(QStringLiteral("球员档案"));
    heading->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(heading);

    nameLabel_ = new QLabel(QStringLiteral("尚未创建球员"));
    nameLabel_->setObjectName(QStringLiteral("ScoreTeam"));
    layout->addWidget(nameLabel_);

    metaLabel_ = new QLabel;
    metaLabel_->setObjectName(QStringLiteral("Muted"));
    metaLabel_->setWordWrap(true);
    layout->addWidget(metaLabel_);

    overallLabel_ = new QLabel(QStringLiteral("—"));
    overallLabel_->setObjectName(QStringLiteral("BigNumber"));
    layout->addWidget(overallLabel_);

    abilityLabel_ = new QLabel;
    abilityLabel_->setWordWrap(true);
    layout->addWidget(abilityLabel_);

    summaryLabel_ = new QLabel;
    summaryLabel_->setObjectName(QStringLiteral("Muted"));
    summaryLabel_->setWordWrap(true);
    layout->addWidget(summaryLabel_);

    auto* stageTitle = new QLabel(QStringLiteral("当前阶段"));
    stageTitle->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(stageTitle);

    stageLabel_ = new QLabel;
    stageLabel_->setWordWrap(true);
    layout->addWidget(stageLabel_);

    actionArea_ = new QWidget;
    actionLayout_ = new QVBoxLayout(actionArea_);
    actionLayout_->setContentsMargins(0, 0, 0, 0);
    actionLayout_->setSpacing(6);
    layout->addWidget(actionArea_);

    auto* logTitle = new QLabel(QStringLiteral("生涯记录"));
    logTitle->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(logTitle);

    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    layout->addWidget(logView_, 1);
    return card;
}

QWidget* PersonalPage::buildTabs()
{
    tabs_ = new QTabWidget;

    auto* seasonPage = new QWidget;
    auto* seasonLayout = new QVBoxLayout(seasonPage);
    seasonLayout->setContentsMargins(8, 8, 8, 8);
    seasonSummaryLabel_ = new QLabel(QStringLiteral("尚未进行赛季。"));
    seasonSummaryLabel_->setWordWrap(true);
    seasonLayout->addWidget(seasonSummaryLabel_);
    seasonStatsTable_ = new QTableWidget;
    ui::configureTable(seasonStatsTable_, seasonStatHeaders);
    // 两列的表：项目列吸收剩余宽度，数值列固定宽度，数字右对齐后上下整齐。
    seasonStatsTable_->horizontalHeader()->setStretchLastSection(false);
    seasonStatsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    seasonStatsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    seasonStatsTable_->setColumnWidth(1, 120);
    seasonLayout->addWidget(seasonStatsTable_, 1);
    tabs_->addTab(seasonPage, QStringLiteral("本季结果"));

    auto* historyPage = new QWidget;
    auto* historyLayout = new QVBoxLayout(historyPage);
    historyLayout->setContentsMargins(8, 8, 8, 8);
    historyTable_ = new QTableWidget;
    ui::configureTable(historyTable_, historyHeaders);
    ui::configureCompactTable(historyTable_, 1);
    historyLayout->addWidget(historyTable_);
    tabs_->addTab(historyPage, QStringLiteral("生涯历史"));

    auto* teamPage = new QWidget;
    auto* teamLayout = new QVBoxLayout(teamPage);
    teamLayout->setContentsMargins(8, 8, 8, 8);
    teamTable_ = new QTableWidget;
    ui::configureTable(teamTable_, teamHeaders);
    ui::configureCompactTable(teamTable_, 2);
    teamLayout->addWidget(teamTable_);
    tabs_->addTab(teamPage, QStringLiteral("我的球队"));

    auto* standingsPage = new QWidget;
    auto* standingsLayout = new QVBoxLayout(standingsPage);
    standingsLayout->setContentsMargins(8, 8, 8, 8);
    standingsTable_ = new QTableWidget;
    ui::configureTable(standingsTable_, standingsHeaders);
    standingsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    standingsLayout->addWidget(standingsTable_);
    tabs_->addTab(standingsPage, QStringLiteral("联盟战绩"));

    auto* playoffPage = new QWidget;
    auto* playoffLayout = new QVBoxLayout(playoffPage);
    playoffLayout->setContentsMargins(8, 8, 8, 8);
    seriesTable_ = new QTableWidget;
    ui::configureTable(seriesTable_, seriesHeaders);
    seriesTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    playoffLayout->addWidget(seriesTable_, 3);
    auto* gamesCaption = new QLabel(QStringLiteral("逐场比分"));
    gamesCaption->setObjectName(QStringLiteral("SectionTitle"));
    playoffLayout->addWidget(gamesCaption);
    seriesGamesTable_ = new QTableWidget;
    ui::configureTable(seriesGamesTable_, seriesGameHeaders);
    seriesGamesTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    seriesGamesTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    playoffLayout->addWidget(seriesGamesTable_, 2);
    tabs_->addTab(playoffPage, QStringLiteral("季后赛"));

    connect(seriesTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = seriesTable_->currentRow();
        if (!hasLastSeason_ || row < 0 || row >= static_cast<int>(lastSeason_.playoffs.series.size()))
        {
            ui::clearTable(seriesGamesTable_);
            return;
        }
        ui::fillSeriesGamesTable(seriesGamesTable_, lastSeason_.playoffs.series[static_cast<std::size_t>(row)],
                                 lastSeasonMaps_);
    });
    return tabs_;
}

// ==================== 生涯流程 ====================
void PersonalPage::reloadFromData()
{
    // 已开档的生涯持有自己的联盟副本，数据改动不会影响它。
    refresh();
}

void PersonalPage::setBusy(bool busy)
{
    startButton_->setEnabled(context_.hasData() && !busy);
    roundsSpin_->setEnabled(!busy);
    seedSpin_->setEnabled(!busy);
    actionArea_->setEnabled(!busy);
}

void PersonalPage::appendLog(const QString& text)
{
    logView_->appendPlainText(text);
}

void PersonalPage::startCareer()
{
    if (!context_.hasData() || context_.busy()) return;
    const int rounds = roundsSpin_->value();
    const int seed = seedSpin_->value();
    auto created = std::make_shared<std::unique_ptr<nba::PersonalCareerSession>>();
    context_.runTask(
        QStringLiteral("建立个人生涯"),
        [this, rounds, seed, created]() {
            *created = std::make_unique<nba::PersonalCareerSession>(context_.data().teams, context_.data().players,
                                                                    rounds, seed);
        },
        [this, created](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("建立生涯失败：%1").arg(error));
                return;
            }
            session_ = std::move(*created);
            history_.clear();
            hasLastSeason_ = false;
            lastSeason_ = CareerSeasonResult{};
            lastStandings_.clear();
            lastSeasonMaps_ = ui::RosterMaps{};
            logView_->clear();
            appendLog(QStringLiteral("新开一局个人生涯，随机种子 %1。").arg(seedSpin_->value()));
            refresh();
        });
}

void PersonalPage::runAction(const QString& label, std::function<void()> action, std::function<void()> after)
{
    if (!session_ || context_.busy()) return;
    context_.runTask(
        label,
        [action]() { action(); },
        [this, label, after](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("%1失败：%2").arg(label, error));
                appendLog(QStringLiteral("%1失败：%2").arg(label, error));
                return;
            }
            if (after) after();
            statusLabel_->setText(QStringLiteral("%1完成。").arg(label));
            refresh();
        });
}

void PersonalPage::recordSeason()
{
    // 赛季刚结束、还没做任何选择时记录，避免之后的转队改动球队归属。
    const auto& season = *session_->LastSeason();
    const auto& change = *session_->LastPlayerChange();
    const nba::PersonalCareerSummary& summary = session_->Summary();
    const auto& league = session_->League();

    lastSeason_ = season;
    hasLastSeason_ = true;
    lastSeasonTeamId_ = summary.teamId;
    lastSeasonMaps_ = ui::buildRosterMaps(league.teams);
    ui::fillMapsFromOffseason(season.offseason, lastSeasonMaps_);
    lastStandings_ = ui::buildStandings(season.regularSeason, lastSeasonMaps_);

    SeasonRow row;
    row.year = season.year;
    row.teamId = summary.teamId;
    row.teamName = QString::fromStdString(league.teams.at(summary.teamId).name);
    const SeasonTeamStats& record = season.regularSeason.teamStats.at(summary.teamId);
    row.wins = record.wins;
    row.losses = record.losses;
    row.age = change.age;
    const SeasonStats& stats = season.regularSeason.playerStats.at(summary.playerId);
    row.games = stats.gamesPlayed;
    row.points = ui::pointsOf(stats.totals);
    row.minutes = stats.totals.minutes;
    row.pointsPerGame = stats.gamesPlayed > 0 ? static_cast<double>(row.points) / stats.gamesPlayed : 0.0;
    row.twoMade = stats.totals.two_p;
    row.threeMade = stats.totals.three_p;
    row.freeThrows = stats.totals.ft;
    row.rebounds = stats.totals.rebound;
    row.assists = stats.totals.assist;
    row.steals = stats.totals.steal;
    row.blocks = stats.totals.block;
    row.turnovers = stats.totals.turnover;
    row.ratingBefore = change.ratingBefore;
    row.ratingAfter = change.ratingAfter;
    row.ageEffect = change.ageEffect;
    row.performanceEffect = change.performanceEffect;
    row.injuryLevel = change.injuryLevel;
    const auto champion = lastSeasonMaps_.teamNames.find(season.playoffs.championTeamId);
    row.championName = champion != lastSeasonMaps_.teamNames.end() ? champion->second : QStringLiteral("—");
    row.championIsMine = season.playoffs.championTeamId == summary.teamId;
    history_.push_back(row);

    appendLog(QStringLiteral("第 %1 季：%2 %3 胜 %4 负，出场 %5 场，场均 %6 分，综合 %7 → %8，冠军 %9%10")
                  .arg(row.year)
                  .arg(row.teamName)
                  .arg(row.wins)
                  .arg(row.losses)
                  .arg(row.games)
                  .arg(row.pointsPerGame, 0, 'f', 1)
                  .arg(row.ratingBefore)
                  .arg(row.ratingAfter)
                  .arg(row.championName)
                  .arg(row.championIsMine ? QStringLiteral("（本队夺冠）") : QString()));
}

// ==================== 展示 ====================
QString PersonalPage::stageText() const
{
    if (!session_) return QStringLiteral("尚未开始生涯。");
    switch (session_->Stage())
    {
    case nba::PersonalCareerStage::CreateRookie:
        return QStringLiteral("填写新秀姓名并选择位置。");
    case nba::PersonalCareerStage::ChooseRookieOffer:
        return QStringLiteral("收到 %1 份新秀邀约，选择一支球队签约。").arg(session_->Offers().size());
    case nba::PersonalCareerStage::ReadyForSeason:
        return QStringLiteral("可以开始下一季。");
    case nba::PersonalCareerStage::DecideRetirement:
    {
        QStringList reasons;
        const PlayerSeasonChange* change = session_->LastPlayerChange();
        if (change && change->ageRetirement) reasons << QStringLiteral("已达到本人的退役考虑年龄");
        if (change && change->abilityRetirement) reasons << QStringLiteral("综合能力低于续约门槛");
        return QStringLiteral("触发退役考虑（%1）。剩余延期次数 %2。")
            .arg(reasons.join(QStringLiteral("、")))
            .arg(nba::PersonalCareerSession::maximumRetirementDeferrals - session_->Summary().retirementDeferrals);
    }
    case nba::PersonalCareerStage::ChooseOffseasonEvent:
        if (session_->Event())
        {
            return QStringLiteral("休赛期事件：%1").arg(QString::fromUtf8(nba::GetOffseasonEventText(*session_->Event()).title));
        }
        return QStringLiteral("休赛期事件。");
    case nba::PersonalCareerStage::ChooseTransferOffer:
        return QStringLiteral("收到 %1 份换队邀约，可以转投新球队或留在原队。").arg(session_->Offers().size());
    case nba::PersonalCareerStage::Finished:
        return QStringLiteral("本次模拟已结束，可以开始新生涯。");
    case nba::PersonalCareerStage::Retired:
        return QStringLiteral("球员已退役：%1").arg(retirementText());
    }
    return QString();
}

QString PersonalPage::retirementText() const
{
    if (!session_) return QString();
    switch (session_->Retirement())
    {
    case nba::RetirementReason::PlayerChoice:
        return QStringLiteral("主动选择退役");
    case nba::RetirementReason::AgeLimit:
        return QStringLiteral("达到 %1 岁的出赛上限").arg(nba::PersonalCareerSession::maximumPlayingAge);
    case nba::RetirementReason::NoDeferralsLeft:
        return QStringLiteral("已用完 %1 次延期").arg(nba::PersonalCareerSession::maximumRetirementDeferrals);
    default:
        return QStringLiteral("—");
    }
}

void PersonalPage::clearActionArea()
{
    while (QLayoutItem* item = actionLayout_->takeAt(0))
    {
        if (QWidget* widget = item->widget()) widget->deleteLater();
        delete item;
    }
}

void PersonalPage::rebuildActions()
{
    clearActionArea();
    if (!session_) return;

    const auto addButton = [this](const QString& text, bool primary, std::function<void()> onClick) {
        auto* button = new QPushButton(text);
        if (primary) button->setProperty("primary", true);
        connect(button, &QPushButton::clicked, this, onClick);
        actionLayout_->addWidget(button);
        return button;
    };

    switch (session_->Stage())
    {
    case nba::PersonalCareerStage::CreateRookie:
    {
        auto* nameEdit = new QLineEdit;
        nameEdit->setPlaceholderText(QStringLiteral("球员姓名（可留空，默认“我的球员”）"));
        actionLayout_->addWidget(nameEdit);
        auto* positionCombo = new QComboBox;
        for (int i = 0; i < 5; ++i)
        {
            positionCombo->addItem(ui::positionLabel(static_cast<PlayerPosition>(i)), i);
        }
        positionCombo->setCurrentIndex(2);
        actionLayout_->addWidget(positionCombo);
        addButton(QStringLiteral("创建新秀"), true, [this, nameEdit, positionCombo]() {
            const QString name = nameEdit->text().trimmed();
            const auto position = static_cast<PlayerPosition>(positionCombo->currentData().toInt());
            appendLog(QStringLiteral("创建新秀：%1，位置 %2。")
                          .arg(name.isEmpty() ? QStringLiteral("我的球员") : name, positionCombo->currentText()));
            runAction(QStringLiteral("创建新秀"), [this, name, position]() {
                session_->CreateRookie(name.toStdString(), position);
            });
        });
        break;
    }
    case nba::PersonalCareerStage::ChooseRookieOffer:
    {
        const auto& league = session_->League();
        for (const nba::ClubOffer& offer : session_->Offers())
        {
            const QString teamName = QString::fromStdString(league.teams.at(offer.teamId).name);
            addButton(QStringLiteral("签约 %1（%2）").arg(teamName, roleName(offer.starter)), true,
                      [this, offer, teamName]() {
                          appendLog(QStringLiteral("签约 %1，角色 %2。").arg(teamName, roleName(offer.starter)));
                          runAction(QStringLiteral("签约"), [this, offer]() { session_->SignWithTeam(offer.teamId); });
                      });
        }
        addButton(QStringLiteral("结束本次生涯"), false, [this]() {
            runAction(QStringLiteral("结束本次生涯"), [this]() { session_->Finish(); });
        });
        break;
    }
    case nba::PersonalCareerStage::ReadyForSeason:
    {
        addButton(QStringLiteral("模拟下一季"), true, [this]() {
            // 赛季记录在任务结束后、任何退役或转队选择之前写入。
            runAction(QStringLiteral("模拟赛季"),
                      [this]() { session_->SimulateNextSeason(); },
                      [this]() { recordSeason(); });
        });
        addButton(QStringLiteral("主动退役"), false, [this]() {
            runAction(QStringLiteral("主动退役"), [this]() { session_->Retire(); });
        });
        addButton(QStringLiteral("结束本次模拟"), false, [this]() {
            runAction(QStringLiteral("结束本次模拟"), [this]() { session_->Finish(); });
        });
        break;
    }
    case nba::PersonalCareerStage::DecideRetirement:
        addButton(QStringLiteral("正式退役"), true, [this]() {
            runAction(QStringLiteral("正式退役"), [this]() { session_->DecideRetirement(false); });
        });
        addButton(QStringLiteral("延期一年，再打一季"), false, [this]() {
            runAction(QStringLiteral("延期一年"), [this]() { session_->DecideRetirement(true); });
        });
        break;
    case nba::PersonalCareerStage::ChooseOffseasonEvent:
    {
        if (session_->Event())
        {
            const nba::OffseasonEventText text = nba::GetOffseasonEventText(*session_->Event());
            const QString title = QString::fromUtf8(text.title);
            const QString first = QString::fromUtf8(text.firstOption);
            const QString second = QString::fromUtf8(text.secondOption);
            addButton(first, true, [this, first]() {
                appendLog(QStringLiteral("休赛期选择：%1").arg(first));
                runAction(QStringLiteral("休赛期选择"), [this]() { session_->ChooseOffseasonOption(1); });
            });
            addButton(second, false, [this, second]() {
                appendLog(QStringLiteral("休赛期选择：%1").arg(second));
                runAction(QStringLiteral("休赛期选择"), [this]() { session_->ChooseOffseasonOption(2); });
            });
            addButton(QStringLiteral("跳过（%1）").arg(title), false, [this, title]() {
                appendLog(QStringLiteral("跳过休赛期事件：%1").arg(title));
                runAction(QStringLiteral("跳过休赛期事件"), [this]() { session_->ChooseOffseasonOption(0); });
            });
        }
        break;
    }
    case nba::PersonalCareerStage::ChooseTransferOffer:
    {
        const auto& league = session_->League();
        const SeasonResult* season = session_->LastSeason() ? &session_->LastSeason()->regularSeason : nullptr;
        for (const nba::ClubOffer& offer : session_->Offers())
        {
            const QString teamName = QString::fromStdString(league.teams.at(offer.teamId).name);
            QString label = QStringLiteral("转投 %1（%2）").arg(teamName, roleName(offer.starter));
            if (season)
            {
                const auto record = season->teamStats.find(offer.teamId);
                if (record != season->teamStats.end())
                {
                    label += QStringLiteral(" ｜ 上季 %1 胜 %2 负").arg(record->second.wins).arg(record->second.losses);
                }
            }
            addButton(label, true, [this, offer, teamName]() {
                appendLog(QStringLiteral("转队至 %1。").arg(teamName));
                runAction(QStringLiteral("转队"), [this, offer]() { session_->DecideTransfer(offer.teamId); });
            });
        }
        const QString current = QString::fromStdString(league.teams.at(session_->Summary().teamId).name);
        addButton(QStringLiteral("留在 %1").arg(current), false, [this]() {
            runAction(QStringLiteral("留在原队"), [this]() { session_->DecideTransfer(std::nullopt); });
        });
        break;
    }
    case nba::PersonalCareerStage::Finished:
    case nba::PersonalCareerStage::Retired:
        addButton(QStringLiteral("开始新生涯"), true, [this]() { startCareer(); });
        break;
    }
    actionLayout_->addStretch();
    actionArea_->setEnabled(!context_.busy());
}

void PersonalPage::fillProfile()
{
    if (!session_ || !session_->CurrentPlayer())
    {
        nameLabel_->setText(session_ ? QStringLiteral("等待创建新秀") : QStringLiteral("尚未创建球员"));
        metaLabel_->setText(QString());
        overallLabel_->setText(QStringLiteral("—"));
        abilityLabel_->setText(QString());
        summaryLabel_->setText(QString());
        return;
    }

    const player& athlete = *session_->CurrentPlayer();
    const nba::PersonalCareerSummary& summary = session_->Summary();
    const auto& league = session_->League();

    nameLabel_->setText(QString::fromStdString(athlete.name));
    const bool signed_ = summary.playerId != 0;
    const int age = signed_ ? league.players.at(summary.playerId).age : nba::PersonalCareerSession::rookieAge;
    const QString teamName = signed_ ? QString::fromStdString(league.teams.at(summary.teamId).name)
                                    : QStringLiteral("尚未签约");
    metaLabel_->setText(QStringLiteral("%1 ｜ %2 岁 ｜ %3 ｜ %4")
                            .arg(ui::positionLabel(athlete.position))
                            .arg(age)
                            .arg(teamName)
                            .arg(signed_ ? roleName(session_->IsStarter()) : QStringLiteral("新秀")));
    overallLabel_->setText(QStringLiteral("综合 %1").arg(athlete.GetOverallRating()));

    QStringList abilities;
    for (const ui::AbilityField& field : ui::abilityFields())
    {
        abilities << QStringLiteral("%1 %2").arg(QString::fromUtf8(field.label)).arg(athlete.*field.value);
    }
    abilityLabel_->setText(abilities.join(QStringLiteral(" ｜ ")));

    summaryLabel_->setText(QStringLiteral("已打 %1 季 ｜ 累计出场 %2 场 ｜ 总得分 %3 ｜ 冠军 %4 次 ｜ 已用延期 %5/%6")
                               .arg(league.seasonsPlayed)
                               .arg(summary.gamesPlayed)
                               .arg(summary.points)
                               .arg(summary.championships)
                               .arg(summary.retirementDeferrals)
                               .arg(nba::PersonalCareerSession::maximumRetirementDeferrals));
}

void PersonalPage::fillSeasonTab()
{
    ui::clearTable(seasonStatsTable_);
    if (!hasLastSeason_ || history_.empty())
    {
        seasonSummaryLabel_->setText(QStringLiteral("尚未进行赛季。"));
        return;
    }
    const SeasonRow& row = history_.back();
    seasonSummaryLabel_->setText(
        QStringLiteral("第 %1 季 ｜ %2 %3 胜 %4 负 ｜ 综合 %5 → %6（年龄影响 %7，表现影响 %8，伤病：%9）｜ 联盟冠军 %10%11")
            .arg(row.year)
            .arg(row.teamName)
            .arg(row.wins)
            .arg(row.losses)
            .arg(row.ratingBefore)
            .arg(row.ratingAfter)
            .arg(row.ageEffect)
            .arg(row.performanceEffect)
            .arg(injuryText(row.injuryLevel))
            .arg(row.championName)
            .arg(row.championIsMine ? QStringLiteral("（本队夺冠）") : QString()));

    const double games = row.games > 0 ? row.games : 1.0;
    // 单赛季只看出场数和场均：出场数单列一行，其余项目把“场均”写进项目名，不再显示赛季总计。
    struct Line
    {
        QString label;
        double value;
        int decimals;
    };
    const std::vector<Line> lines{
        {QStringLiteral("出场"), static_cast<double>(row.games), 0},
        {QStringLiteral("场均得分"), row.points / games, 1},
        {QStringLiteral("场均两分命中"), row.twoMade / games, 1},
        {QStringLiteral("场均三分命中"), row.threeMade / games, 1},
        {QStringLiteral("场均罚球命中"), row.freeThrows / games, 1},
        {QStringLiteral("场均篮板"), row.rebounds / games, 1},
        {QStringLiteral("场均助攻"), row.assists / games, 1},
        {QStringLiteral("场均抢断"), row.steals / games, 1},
        {QStringLiteral("场均盖帽"), row.blocks / games, 1},
        {QStringLiteral("场均失误"), row.turnovers / games, 1},
        {QStringLiteral("场均上场分钟"), row.games > 0 ? row.minutes / games : 0.0, 1},
    };
    seasonStatsTable_->setRowCount(static_cast<int>(lines.size()));
    for (int r = 0; r < static_cast<int>(lines.size()); ++r)
    {
        const Line& line = lines[static_cast<std::size_t>(r)];
        seasonStatsTable_->setItem(r, 0, ui::textItem(line.label));
        seasonStatsTable_->setItem(r, 1, ui::numberItem(line.value, line.decimals));
    }
    ui::syncHeaderAlignment(seasonStatsTable_);
}

void PersonalPage::fillHistoryTable()
{
    ui::clearTable(historyTable_);
    historyTable_->setRowCount(static_cast<int>(history_.size()));
    for (int r = 0; r < static_cast<int>(history_.size()); ++r)
    {
        const SeasonRow& row = history_[static_cast<std::size_t>(r)];
        historyTable_->setItem(r, 0, ui::centerItem(QString::number(row.year)));
        historyTable_->setItem(r, 1, ui::textItem(row.teamName));
        historyTable_->setItem(r, 2, ui::centerItem(QStringLiteral("%1 - %2").arg(row.wins).arg(row.losses)));
        historyTable_->setItem(r, 3, ui::numberItem(row.age));
        historyTable_->setItem(r, 4, ui::numberItem(row.games));
        historyTable_->setItem(r, 5, ui::numberItem(row.points));
        historyTable_->setItem(r, 6, ui::numberItem(row.pointsPerGame, 1));
        historyTable_->setItem(r, 7, ui::numberItem(row.games > 0 ? row.minutes / row.games : 0.0, 1));
        historyTable_->setItem(r, 8, ui::centerItem(QStringLiteral("%1 → %2").arg(row.ratingBefore).arg(row.ratingAfter)));
        historyTable_->setItem(r, 9, ui::textItem(row.championIsMine ? QStringLiteral("%1（本队）").arg(row.championName)
                                                                     : row.championName));
    }
    ui::syncHeaderAlignment(historyTable_);
}

void PersonalPage::fillMyTeam()
{
    ui::clearTable(teamTable_);
    if (!session_ || session_->Summary().teamId == 0) return;
    const auto& league = session_->League();
    const int teamId = session_->Summary().teamId;
    const auto found = league.teams.find(teamId);
    if (found == league.teams.end()) return;
    const team& club = found->second;
    const int myId = session_->Summary().playerId;

    teamTable_->setRowCount(static_cast<int>(club.playerlist.size()));
    for (int row = 0; row < static_cast<int>(club.playerlist.size()); ++row)
    {
        const player& athlete = club.playerlist[static_cast<std::size_t>(row)];
        teamTable_->setItem(row, 0, ui::centerItem(ui::starterRole(static_cast<std::size_t>(row))));
        teamTable_->setItem(row, 1, ui::centerItem(ui::positionShort(athlete.position)));
        teamTable_->setItem(row, 2, ui::textItem(QString::fromStdString(athlete.name)));
        teamTable_->setItem(row, 3, ui::numberItem(athlete.GetOverallRating()));
        const auto& fields = ui::abilityFields();
        for (int i = 0; i < static_cast<int>(fields.size()); ++i)
        {
            teamTable_->setItem(row, 4 + i, ui::numberItem(athlete.*fields[static_cast<std::size_t>(i)].value));
        }
        if (athlete.id == myId)
        {
            // 半透明琥珀底，深浅两套配色下都看得出是自己。
            for (int column = 0; column < teamTable_->columnCount(); ++column)
            {
                if (auto* item = teamTable_->item(row, column)) item->setBackground(QColor(242, 160, 61, 56));
            }
        }
    }
    ui::syncHeaderAlignment(teamTable_);
}

void PersonalPage::refresh()
{
    stageLabel_->setText(stageText());
    fillProfile();
    rebuildActions();
    fillSeasonTab();
    fillHistoryTable();
    fillMyTeam();

    if (hasLastSeason_)
    {
        ui::fillStandingsTable(standingsTable_, lastStandings_);
        ui::fillSeriesTable(seriesTable_, lastSeason_.playoffs, lastSeasonMaps_);
        if (!lastSeason_.playoffs.series.empty()) seriesTable_->selectRow(0);
        else ui::clearTable(seriesGamesTable_);
    }
    else
    {
        ui::clearTable(standingsTable_);
        ui::clearTable(seriesTable_);
        ui::clearTable(seriesGamesTable_);
    }

    if (!session_)
    {
        statusLabel_->setText(context_.hasData()
                                  ? QStringLiteral("尚未开始生涯。设置回合数和种子后点击“开始新生涯”。")
                                  : QStringLiteral("尚未载入球队数据。"));
    }
    else
    {
        statusLabel_->setText(QStringLiteral("生涯进行中：已打 %1 季。").arg(session_->League().seasonsPlayed));
    }
    setBusy(context_.busy());
}
