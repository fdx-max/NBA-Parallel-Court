#include "league_page.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
const QStringList standingsHeaders{QStringLiteral("排名"), QStringLiteral("球队"), QStringLiteral("胜"),
                                   QStringLiteral("负"), QStringLiteral("胜率%"), QStringLiteral("场均得分"),
                                   QStringLiteral("场均失分"), QStringLiteral("净胜分"),
                                   QStringLiteral("总得分"), QStringLiteral("总失分")};
const QStringList playerHeaders{QStringLiteral("球员"), QStringLiteral("球队"), QStringLiteral("位置"),
                                QStringLiteral("出场"), QStringLiteral("场均分钟"), QStringLiteral("场均得分"),
                                QStringLiteral("场均篮板"), QStringLiteral("场均助攻"), QStringLiteral("场均抢断"),
                                QStringLiteral("场均盖帽"), QStringLiteral("场均失误")};
const QStringList seriesHeaders{QStringLiteral("轮次"), QStringLiteral("高种子"), QStringLiteral("低种子"),
                                QStringLiteral("大比分"), QStringLiteral("晋级"), QStringLiteral("逐场比分")};
const QStringList seriesGameHeaders{QStringLiteral("场次"), QStringLiteral("主队"), QStringLiteral("比分"),
                                    QStringLiteral("客队")};
const QStringList offseasonHeaders{QStringLiteral("球队"), QStringLiteral("球员"), QStringLiteral("年龄"),
                                   QStringLiteral("评分前"), QStringLiteral("评分后"), QStringLiteral("变化"),
                                   QStringLiteral("年龄影响"), QStringLiteral("表现影响"), QStringLiteral("伤病"),
                                   QStringLiteral("退役"), QStringLiteral("新秀补位")};
const QStringList rosterHeaders{QStringLiteral("角色"), QStringLiteral("位置"), QStringLiteral("姓名"),
                                QStringLiteral("年龄"), QStringLiteral("综合"), QStringLiteral("近篮"),
                                QStringLiteral("中投"), QStringLiteral("三分"), QStringLiteral("罚球"),
                                QStringLiteral("控球"), QStringLiteral("外防"), QStringLiteral("篮板"),
                                QStringLiteral("体能")};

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

LeaguePage::LeaguePage(AppContext& context, QWidget* parent) : QWidget(parent), context_(context)
{
    setObjectName(QStringLiteral("PageRoot"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("联盟生涯"));
    title->setObjectName(QStringLiteral("PageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch();
    root->addLayout(titleRow);

    root->addWidget(buildControlCard());

    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    body->addWidget(buildHistoryPanel(), 2);
    body->addWidget(buildTabs(), 7);
    root->addLayout(body, 1);

    connect(&context_, &AppContext::dataChanged, this, &LeaguePage::reloadFromData);
    connect(&context_, &AppContext::busyChanged, this, &LeaguePage::setBusy);

    reloadFromData();
    setBusy(context_.busy());
}

// ==================== 界面搭建 ====================
QWidget* LeaguePage::buildControlCard()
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
    seedSpin_->setValue(42);

    startButton_ = new QPushButton(QStringLiteral("开始新生涯"));
    startButton_->setProperty("primary", true);
    nextButton_ = new QPushButton(QStringLiteral("推进下一季"));
    countSpin_ = new QSpinBox;
    countSpin_->setRange(2, 20);
    countSpin_->setValue(3);
    multiButton_ = new QPushButton(QStringLiteral("推进多季"));
    clearButton_ = new QPushButton(QStringLiteral("清空生涯"));

    row->addWidget(roundsLabel);
    row->addWidget(roundsSpin_);
    row->addSpacing(10);
    row->addWidget(seedLabel);
    row->addWidget(seedSpin_);
    row->addSpacing(16);
    row->addWidget(startButton_);
    row->addWidget(nextButton_);
    row->addWidget(countSpin_);
    row->addWidget(multiButton_);
    row->addWidget(clearButton_);
    row->addStretch();
    layout->addLayout(row);

    auto* infoRow = new QHBoxLayout;
    statusLabel_ = new QLabel;
    statusLabel_->setObjectName(QStringLiteral("Muted"));
    statusLabel_->setWordWrap(true);
    championLabel_ = new QLabel;
    championLabel_->setObjectName(QStringLiteral("SectionTitle"));
    championLabel_->setWordWrap(true);
    infoRow->addWidget(statusLabel_, 3);
    infoRow->addWidget(championLabel_, 2);
    layout->addLayout(infoRow);

    connect(startButton_, &QPushButton::clicked, this, &LeaguePage::startCareer);
    connect(nextButton_, &QPushButton::clicked, this, [this] { advanceSeasons(1); });
    connect(multiButton_, &QPushButton::clicked, this, [this] { advanceSeasons(countSpin_->value()); });
    connect(clearButton_, &QPushButton::clicked, this, &LeaguePage::clearCareer);
    return card;
}

QWidget* LeaguePage::buildHistoryPanel()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto* heading = new QLabel(QStringLiteral("赛季历史"));
    heading->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(heading);

    historyList_ = new QListWidget;
    layout->addWidget(historyList_, 1);

    connect(historyList_, &QListWidget::currentRowChanged, this, [this](int row) { showSeason(row); });
    return card;
}

QWidget* LeaguePage::buildTabs()
{
    tabs_ = new QTabWidget;

    auto* standingsPage = new QWidget;
    auto* standingsLayout = new QVBoxLayout(standingsPage);
    standingsLayout->setContentsMargins(8, 8, 8, 8);
    standingsTable_ = new QTableWidget;
    ui::configureTable(standingsTable_, standingsHeaders);
    standingsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    standingsLayout->addWidget(standingsTable_);
    tabs_->addTab(standingsPage, QStringLiteral("常规赛战绩"));

    auto* playerPage = new QWidget;
    auto* playerLayout = new QVBoxLayout(playerPage);
    playerLayout->setContentsMargins(8, 8, 8, 8);
    playerTable_ = new QTableWidget;
    ui::configureTable(playerTable_, playerHeaders);
    playerTable_->setSortingEnabled(true);
    ui::configureCompactTable(playerTable_, 0);
    playerLayout->addWidget(playerTable_);
    tabs_->addTab(playerPage, QStringLiteral("球员统计"));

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
    tabs_->addTab(playoffPage, QStringLiteral("季后赛对阵"));

    auto* offseasonPage = new QWidget;
    auto* offseasonLayout = new QVBoxLayout(offseasonPage);
    offseasonLayout->setContentsMargins(8, 8, 8, 8);
    offseasonFilter_ = new QCheckBox(QStringLiteral("只看评分变化、受伤或退役的球员"));
    offseasonLayout->addWidget(offseasonFilter_);
    offseasonTable_ = new QTableWidget;
    ui::configureTable(offseasonTable_, offseasonHeaders);
    offseasonTable_->setSortingEnabled(true);
    ui::configureCompactTable(offseasonTable_, 1);
    offseasonLayout->addWidget(offseasonTable_);
    tabs_->addTab(offseasonPage, QStringLiteral("休赛期变化"));

    auto* rosterPage = new QWidget;
    auto* rosterLayout = new QVBoxLayout(rosterPage);
    rosterLayout->setContentsMargins(8, 8, 8, 8);
    auto* rosterRow = new QHBoxLayout;
    auto* rosterLabel = new QLabel(QStringLiteral("查看球队"));
    rosterLabel->setObjectName(QStringLiteral("Muted"));
    rosterTeamCombo_ = new QComboBox;
    rosterTeamCombo_->setMinimumWidth(200);
    rosterRow->addWidget(rosterLabel);
    rosterRow->addWidget(rosterTeamCombo_);
    rosterRow->addStretch();
    rosterLayout->addLayout(rosterRow);
    rosterTable_ = new QTableWidget;
    ui::configureTable(rosterTable_, rosterHeaders);
    ui::configureCompactTable(rosterTable_, 2);
    rosterLayout->addWidget(rosterTable_);
    tabs_->addTab(rosterPage, QStringLiteral("当前阵容"));

    connect(offseasonFilter_, &QCheckBox::toggled, this, &LeaguePage::fillOffseasonTable);
    connect(rosterTeamCombo_, &QComboBox::currentIndexChanged, this, &LeaguePage::showCurrentRoster);
    connect(seriesTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = seriesTable_->currentRow();
        if (shownIndex_ < 0 || shownIndex_ >= static_cast<int>(history_.size()) || row < 0)
        {
            ui::clearTable(seriesGamesTable_);
            return;
        }
        const PlayoffResult& playoffs = history_[static_cast<std::size_t>(shownIndex_)].result.playoffs;
        if (row >= static_cast<int>(playoffs.series.size()))
        {
            ui::clearTable(seriesGamesTable_);
            return;
        }
        ui::fillSeriesGamesTable(seriesGamesTable_, playoffs.series[static_cast<std::size_t>(row)],
                                 history_[static_cast<std::size_t>(shownIndex_)].maps);
    });
    return tabs_;
}

// ==================== 生涯流程 ====================
void LeaguePage::reloadFromData()
{
    // 生涯使用开档时的阵容副本，数据改动不会影响已开档的生涯。
    refreshSummary();
    refreshButtons();
}

void LeaguePage::setBusy(bool busy)
{
    refreshButtons();
    roundsSpin_->setEnabled(!busy);
    seedSpin_->setEnabled(!busy);
    countSpin_->setEnabled(!busy);
}

void LeaguePage::refreshButtons()
{
    const bool idle = !context_.busy();
    const bool ready = context_.hasData() && idle;
    startButton_->setEnabled(ready);
    nextButton_->setEnabled(ready && runtime_ != nullptr);
    multiButton_->setEnabled(ready && runtime_ != nullptr);
    clearButton_->setEnabled(idle && (runtime_ != nullptr || !history_.empty()));
}

void LeaguePage::startCareer()
{
    if (!context_.hasData() || context_.busy()) return;
    const int rounds = roundsSpin_->value();
    const unsigned int seed = static_cast<unsigned int>(seedSpin_->value());
    auto runtime = std::make_shared<CareerRuntime>();

    context_.runTask(
        QStringLiteral("建立联盟生涯"),
        [this, seed, runtime]() {
            runtime->engine.seed(seed);
            runtime->career = MakeCareer(context_.data().teams, context_.data().players, runtime->engine);
        },
        [this, runtime](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("建立生涯失败：%1").arg(error));
                return;
            }
            runtime_ = runtime;
            history_.clear();
            historyList_->clear();
            shownIndex_ = -1;
            showSeason(-1);
            refreshRosterCombo();
            refreshSummary();
            refreshButtons();
        });
}

void LeaguePage::advanceSeasons(int count)
{
    if (!runtime_ || context_.busy() || count <= 0) return;
    // 回合数在界面线程先读好，工作线程不再访问控件。
    const int rounds = roundsSpin_->value();
    auto results = std::make_shared<std::vector<CareerSeasonResult>>();
    results->reserve(static_cast<std::size_t>(count));

    context_.runTask(
        count == 1 ? QStringLiteral("推进一个赛季") : QStringLiteral("推进 %1 个赛季").arg(count),
        [this, count, rounds, results]() {
            for (int i = 0; i < count; ++i)
            {
                results->push_back(SimulateCareerSeason(runtime_->career, rounds, runtime_->engine));
            }
        },
        [this, results](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("赛季推进失败：%1").arg(error));
                refreshButtons();
                return;
            }
            appendViews(std::move(*results));
            refreshSummary();
            refreshButtons();
        });
}

void LeaguePage::appendViews(std::vector<CareerSeasonResult>&& results)
{
    // 展示用的名称和位置在界面线程整理，比赛数据本身来自引擎返回的结果。
    const ui::RosterMaps currentMaps = runtime_ ? ui::buildRosterMaps(runtime_->career.teams) : ui::RosterMaps{};
    for (CareerSeasonResult& result : results)
    {
        SeasonView view;
        view.year = result.year;
        view.maps = currentMaps;
        ui::fillMapsFromOffseason(result.offseason, view.maps);
        view.standings = ui::buildStandings(result.regularSeason, view.maps);
        view.players = ui::buildPlayerRows(result.regularSeason, view.maps);
        view.result = std::move(result);

        const auto champion = view.maps.teamNames.find(view.result.playoffs.championTeamId);
        const QString championName = champion != view.maps.teamNames.end() ? champion->second : QStringLiteral("—");
        historyList_->addItem(QStringLiteral("第 %1 季 ｜ 冠军 %2").arg(view.year).arg(championName));
        history_.push_back(std::move(view));
    }
    if (!history_.empty())
    {
        historyList_->setCurrentRow(static_cast<int>(history_.size()) - 1);
    }
}

void LeaguePage::clearCareer()
{
    runtime_.reset();
    history_.clear();
    historyList_->clear();
    shownIndex_ = -1;
    showSeason(-1);
    ui::clearTable(rosterTable_);
    rosterTeamCombo_->clear();
    refreshSummary();
    refreshButtons();
}

void LeaguePage::refreshRosterCombo()
{
    rosterTeamCombo_->blockSignals(true);
    rosterTeamCombo_->clear();
    if (runtime_)
    {
        std::vector<int> ids;
        for (const auto& entry : runtime_->career.teams) ids.push_back(entry.first);
        std::sort(ids.begin(), ids.end(), [this](int left, int right) {
            return runtime_->career.teams.at(left).name < runtime_->career.teams.at(right).name;
        });
        for (int id : ids)
        {
            rosterTeamCombo_->addItem(QString::fromStdString(runtime_->career.teams.at(id).name), id);
        }
    }
    rosterTeamCombo_->blockSignals(false);
    showCurrentRoster();
}

// ==================== 结果展示 ====================
void LeaguePage::showSeason(int index)
{
    shownIndex_ = index;
    if (index < 0 || index >= static_cast<int>(history_.size()))
    {
        ui::clearTable(standingsTable_);
        ui::clearTable(playerTable_);
        ui::clearTable(seriesTable_);
        ui::clearTable(seriesGamesTable_);
        ui::clearTable(offseasonTable_);
        return;
    }

    const SeasonView& view = history_[static_cast<std::size_t>(index)];
    ui::fillStandingsTable(standingsTable_, view.standings);
    ui::fillPlayerTable(playerTable_, view.players, QString());
    ui::fillSeriesTable(seriesTable_, view.result.playoffs, view.maps);
    if (!view.result.playoffs.series.empty()) seriesTable_->selectRow(0);
    else ui::clearTable(seriesGamesTable_);
    fillOffseasonTable();
}

void LeaguePage::fillOffseasonTable()
{
    if (shownIndex_ < 0 || shownIndex_ >= static_cast<int>(history_.size()))
    {
        ui::clearTable(offseasonTable_);
        return;
    }
    const SeasonView& view = history_[static_cast<std::size_t>(shownIndex_)];
    const bool onlyChanged = offseasonFilter_->isChecked();

    std::vector<const PlayerSeasonChange*> changes;
    for (const PlayerSeasonChange& change : view.result.offseason)
    {
        const bool interesting = change.ratingBefore != change.ratingAfter || change.injuryLevel > 0 ||
                                 change.rookieId != 0 || change.ageRetirement || change.abilityRetirement;
        if (onlyChanged && !interesting) continue;
        changes.push_back(&change);
    }
    // 按评分变化从大到小排，方便先看成长和衰退最明显的球员。
    std::stable_sort(changes.begin(), changes.end(), [](const PlayerSeasonChange* a, const PlayerSeasonChange* b) {
        const int left = a->ratingAfter - a->ratingBefore;
        const int right = b->ratingAfter - b->ratingBefore;
        if (left != right) return left > right;
        return a->playerId < b->playerId;
    });

    const bool sorting = offseasonTable_->isSortingEnabled();
    offseasonTable_->setSortingEnabled(false);
    ui::clearTable(offseasonTable_);
    offseasonTable_->setRowCount(static_cast<int>(changes.size()));
    for (int row = 0; row < static_cast<int>(changes.size()); ++row)
    {
        const PlayerSeasonChange& change = *changes[static_cast<std::size_t>(row)];
        const auto team = view.maps.teamNames.find(change.teamId);
        offseasonTable_->setItem(row, 0, ui::textItem(team != view.maps.teamNames.end()
                                                          ? team->second
                                                          : QStringLiteral("球队 %1").arg(change.teamId)));
        offseasonTable_->setItem(row, 1, ui::textItem(QString::fromStdString(change.name)));
        offseasonTable_->setItem(row, 2, ui::numberItem(change.age));
        offseasonTable_->setItem(row, 3, ui::numberItem(change.ratingBefore));
        offseasonTable_->setItem(row, 4, ui::numberItem(change.ratingAfter));
        offseasonTable_->setItem(row, 5, ui::numberItem(change.ratingAfter - change.ratingBefore));
        offseasonTable_->setItem(row, 6, ui::numberItem(change.ageEffect));
        offseasonTable_->setItem(row, 7, ui::numberItem(change.performanceEffect));
        offseasonTable_->setItem(row, 8, ui::centerItem(injuryText(change.injuryLevel)));

        QStringList reasons;
        if (change.ageRetirement) reasons << QStringLiteral("达到退役年龄");
        if (change.abilityRetirement) reasons << QStringLiteral("低于能力门槛");
        offseasonTable_->setItem(row, 9, ui::textItem(reasons.isEmpty() ? QStringLiteral("—") : reasons.join(QStringLiteral("、"))));
        offseasonTable_->setItem(row, 10, ui::centerItem(change.rookieId != 0
                                                             ? QStringLiteral("Rookie #%1").arg(change.rookieId)
                                                             : QStringLiteral("—")));
    }
    offseasonTable_->setSortingEnabled(sorting);
    ui::syncHeaderAlignment(offseasonTable_);
}

void LeaguePage::showCurrentRoster()
{
    ui::clearTable(rosterTable_);
    if (!runtime_ || rosterTeamCombo_->currentIndex() < 0) return;
    const int teamId = rosterTeamCombo_->currentData().toInt();
    const auto found = runtime_->career.teams.find(teamId);
    if (found == runtime_->career.teams.end()) return;
    const team& club = found->second;

    rosterTable_->setRowCount(static_cast<int>(club.playerlist.size()));
    for (int row = 0; row < static_cast<int>(club.playerlist.size()); ++row)
    {
        const player& athlete = club.playerlist[static_cast<std::size_t>(row)];
        const auto status = runtime_->career.players.find(athlete.id);
        rosterTable_->setItem(row, 0, ui::centerItem(ui::starterRole(static_cast<std::size_t>(row))));
        rosterTable_->setItem(row, 1, ui::centerItem(ui::positionShort(athlete.position)));
        auto* nameItem = ui::textItem(QString::fromStdString(athlete.name));
        if (status != runtime_->career.players.end())
        {
            nameItem->setToolTip(QStringLiteral("退役考虑年龄 %1 ｜ 最低能力门槛 %2")
                                     .arg(status->second.retirementAge)
                                     .arg(status->second.minimumRating));
        }
        rosterTable_->setItem(row, 2, nameItem);
        rosterTable_->setItem(row, 3, status != runtime_->career.players.end()
                                      ? ui::numberItem(status->second.age)
                                      : ui::centerItem(QStringLiteral("—")));
        rosterTable_->setItem(row, 4, ui::numberItem(athlete.GetOverallRating()));
        const auto& fields = ui::abilityFields();
        for (int i = 0; i < static_cast<int>(fields.size()); ++i)
        {
            rosterTable_->setItem(row, 5 + i, ui::numberItem(athlete.*fields[static_cast<std::size_t>(i)].value));
        }
    }
    ui::syncHeaderAlignment(rosterTable_);
}

void LeaguePage::refreshSummary()
{
    if (!runtime_)
    {
        statusLabel_->setText(context_.hasData()
                                  ? QStringLiteral("尚未开始生涯。设置回合数和种子后点击“开始新生涯”。")
                                  : QStringLiteral("尚未载入球队数据。"));
        championLabel_->setText(QString());
        return;
    }

    int improved = 0;
    int declined = 0;
    int retired = 0;
    if (!history_.empty())
    {
        const SeasonView& last = history_.back();
        for (const PlayerSeasonChange& change : last.result.offseason)
        {
            improved += change.ratingAfter > change.ratingBefore ? 1 : 0;
            declined += change.ratingAfter < change.ratingBefore ? 1 : 0;
            retired += change.rookieId != 0 ? 1 : 0;
        }
    }

    statusLabel_->setText(QStringLiteral("已进行 %1 个赛季 ｜ 现役球员 %2 人 ｜ 上一季休赛期：进步 %3 人、下滑 %4 人、退役补位 %5 人")
                              .arg(runtime_->career.seasonsPlayed)
                              .arg(runtime_->career.players.size())
                              .arg(improved)
                              .arg(declined)
                              .arg(retired));

    // 冠军榜按夺冠次数从多到少列出。
    std::map<int, int> titles;
    for (const SeasonView& view : history_) ++titles[view.result.playoffs.championTeamId];
    std::vector<std::pair<int, int>> ordered;
    for (const auto& entry : titles) ordered.push_back({entry.second, entry.first});
    std::sort(ordered.begin(), ordered.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        if (a.first != b.first) return a.first > b.first;
        return a.second < b.second;
    });
    QStringList parts;
    for (const auto& entry : ordered)
    {
        // 球队名称取自最近一季的对照表，名称在生涯中不会变化。
        QString teamName = QStringLiteral("球队 %1").arg(entry.second);
        if (!history_.empty())
        {
            const auto name = history_.back().maps.teamNames.find(entry.second);
            if (name != history_.back().maps.teamNames.end()) teamName = name->second;
        }
        parts << QStringLiteral("%1 ×%2").arg(teamName).arg(entry.first);
    }
    championLabel_->setText(parts.isEmpty() ? QStringLiteral("冠军榜：暂无")
                                            : QStringLiteral("冠军榜：%1").arg(parts.join(QStringLiteral("、"))));
}
