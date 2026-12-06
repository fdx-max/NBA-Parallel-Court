#include "season_page.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <random>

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
const QStringList scheduleHeaders{QStringLiteral("场次"), QStringLiteral("主队"), QStringLiteral("主队得分"),
                                  QStringLiteral("客队得分"), QStringLiteral("客队"), QStringLiteral("结果")};
const QStringList seriesHeaders{QStringLiteral("轮次"), QStringLiteral("高种子"), QStringLiteral("低种子"),
                                QStringLiteral("大比分"), QStringLiteral("晋级"), QStringLiteral("逐场比分")};
const QStringList seriesGameHeaders{QStringLiteral("场次"), QStringLiteral("主队"), QStringLiteral("比分"),
                                    QStringLiteral("客队")};
const QStringList tacticsHeaders{QStringLiteral("球队"), QStringLiteral("进攻战术"), QStringLiteral("防守战术")};
}

SeasonPage::SeasonPage(AppContext& context, QWidget* parent) : QWidget(parent), context_(context)
{
    setObjectName(QStringLiteral("PageRoot"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("常规赛"));
    title->setObjectName(QStringLiteral("PageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch();
    root->addLayout(titleRow);

    root->addWidget(buildControlCard());

    tabs_ = new QTabWidget;
    tabs_->addTab(buildStandingsTab(), QStringLiteral("战绩榜"));
    tabs_->addTab(buildPlayerTab(), QStringLiteral("球员统计"));
    tabs_->addTab(buildScheduleTab(), QStringLiteral("赛程比分"));
    tabs_->addTab(buildPlayoffTab(), QStringLiteral("季后赛"));
    tabs_->addTab(buildTacticsTab(), QStringLiteral("球队战术"));
    root->addWidget(tabs_, 1);

    connect(&context_, &AppContext::dataChanged, this, &SeasonPage::reloadFromData);
    connect(&context_, &AppContext::busyChanged, this, &SeasonPage::setBusy);

    reloadFromData();
    setBusy(context_.busy());
}

// ==================== 界面搭建 ====================
QWidget* SeasonPage::buildControlCard()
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

    seasonButton_ = new QPushButton(QStringLiteral("模拟常规赛"));
    seasonButton_->setProperty("primary", true);
    playoffButton_ = new QPushButton(QStringLiteral("模拟季后赛"));
    clearButton_ = new QPushButton(QStringLiteral("清空结果"));

    row->addWidget(roundsLabel);
    row->addWidget(roundsSpin_);
    row->addSpacing(10);
    row->addWidget(seedLabel);
    row->addWidget(seedSpin_);
    row->addSpacing(16);
    row->addWidget(seasonButton_);
    row->addWidget(playoffButton_);
    row->addWidget(clearButton_);
    row->addStretch();
    layout->addLayout(row);

    statusLabel_ = new QLabel;
    statusLabel_->setObjectName(QStringLiteral("Muted"));
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    connect(seasonButton_, &QPushButton::clicked, this, &SeasonPage::simulateSeason);
    connect(playoffButton_, &QPushButton::clicked, this, &SeasonPage::simulatePlayoffs);
    connect(clearButton_, &QPushButton::clicked, this, &SeasonPage::clearResults);
    return card;
}

QWidget* SeasonPage::buildStandingsTab()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    standingsTable_ = new QTableWidget;
    ui::configureTable(standingsTable_, standingsHeaders);
    standingsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout->addWidget(standingsTable_);
    return page;
}

QWidget* SeasonPage::buildPlayerTab()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);

    auto* filterRow = new QHBoxLayout;
    auto* label = new QLabel(QStringLiteral("按球队筛选"));
    label->setObjectName(QStringLiteral("Muted"));
    playerFilter_ = new QComboBox;
    playerFilter_->setMinimumWidth(180);
    filterRow->addWidget(label);
    filterRow->addWidget(playerFilter_);
    filterRow->addStretch();
    layout->addLayout(filterRow);

    playerTable_ = new QTableWidget;
    ui::configureTable(playerTable_, playerHeaders);
    playerTable_->setSortingEnabled(true);
    ui::configureCompactTable(playerTable_, 0);
    layout->addWidget(playerTable_);

    connect(playerFilter_, &QComboBox::currentIndexChanged, this, &SeasonPage::fillPlayerTable);
    return page;
}

QWidget* SeasonPage::buildScheduleTab()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);

    auto* filterRow = new QHBoxLayout;
    auto* label = new QLabel(QStringLiteral("按球队筛选"));
    label->setObjectName(QStringLiteral("Muted"));
    scheduleFilter_ = new QComboBox;
    scheduleFilter_->setMinimumWidth(180);
    filterRow->addWidget(label);
    filterRow->addWidget(scheduleFilter_);
    filterRow->addStretch();
    layout->addLayout(filterRow);

    scheduleTable_ = new QTableWidget;
    ui::configureTable(scheduleTable_, scheduleHeaders);
    scheduleTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    scheduleTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    layout->addWidget(scheduleTable_);

    connect(scheduleFilter_, &QComboBox::currentIndexChanged, this, &SeasonPage::fillSchedule);
    return page;
}

QWidget* SeasonPage::buildPlayoffTab()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);

    championLabel_ = new QLabel(QStringLiteral("尚未模拟季后赛"));
    championLabel_->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(championLabel_);

    seriesTable_ = new QTableWidget;
    ui::configureTable(seriesTable_, seriesHeaders);
    seriesTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    layout->addWidget(seriesTable_, 3);

    auto* gamesCaption = new QLabel(QStringLiteral("逐场比分"));
    gamesCaption->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(gamesCaption);

    seriesGamesTable_ = new QTableWidget;
    ui::configureTable(seriesGamesTable_, seriesGameHeaders);
    seriesGamesTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    seriesGamesTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(seriesGamesTable_, 2);

    connect(seriesTable_, &QTableWidget::itemSelectionChanged, this, &SeasonPage::showSelectedSeries);
    return page;
}

QWidget* SeasonPage::buildTacticsTab()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);

    tacticsTable_ = new QTableWidget;
    ui::configureTable(tacticsTable_, tacticsHeaders);
    tacticsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    tacticsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tacticsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(tacticsTable_);
    return page;
}

// ==================== 数据刷新 ====================
void SeasonPage::reloadFromData()
{
    // 数据被重新加载或编辑后，已有赛季结果不再对应当前阵容。
    if (hasSeason_ || hasPlayoffs_) stale_ = true;
    refreshTacticsTable();
    refreshStatus();
    // 构造阶段数据还没载入，按钮因“无数据”被关掉；载入完成后在这里重新启用。
    setBusy(context_.busy());
}

void SeasonPage::setBusy(bool busy)
{
    const bool ready = context_.hasData() && !busy;
    seasonButton_->setEnabled(ready);
    playoffButton_->setEnabled(ready && hasSeason_);
    clearButton_->setEnabled(!busy && (hasSeason_ || hasPlayoffs_));
    roundsSpin_->setEnabled(!busy);
    seedSpin_->setEnabled(!busy);
    for (QComboBox* combo : tacticCombos_) combo->setEnabled(!busy);
    refreshStatus();
}

void SeasonPage::refreshTacticsTable()
{
    for (QComboBox* combo : tacticCombos_) combo->deleteLater();
    tacticCombos_.clear();
    ui::clearTable(tacticsTable_);
    if (!context_.hasData()) return;

    std::vector<int> teamIds;
    for (const auto& entry : context_.data().teams) teamIds.push_back(entry.first);
    std::sort(teamIds.begin(), teamIds.end(), [this](int left, int right) {
        return context_.data().teams.at(left).name < context_.data().teams.at(right).name;
    });

    tacticsTable_->setRowCount(static_cast<int>(teamIds.size()));
    for (int row = 0; row < static_cast<int>(teamIds.size()); ++row)
    {
        const int teamId = teamIds[static_cast<std::size_t>(row)];
        const team& club = context_.data().teams.at(teamId);
        auto* nameItem = ui::textItem(QString::fromStdString(club.name));
        nameItem->setData(Qt::UserRole, teamId);
        tacticsTable_->setItem(row, 0, nameItem);

        auto makeCombo = [this, teamId](bool offense) {
            auto* combo = new QComboBox;
            for (int i = 0; i < 4; ++i)
            {
                combo->addItem(offense ? ui::offenseName(static_cast<OffenseTactic>(i))
                                       : ui::defenseName(static_cast<DefenseTactic>(i)),
                               i);
                combo->setItemData(i, offense ? ui::offenseDescription(static_cast<OffenseTactic>(i))
                                             : ui::defenseDescription(static_cast<DefenseTactic>(i)),
                                   Qt::ToolTipRole);
            }
            const Tactics& current = context_.data().teams.at(teamId).tactics;
            combo->setCurrentIndex(offense ? static_cast<int>(current.offense)
                                           : static_cast<int>(current.defense));
            connect(combo, &QComboBox::currentIndexChanged, this, [this, teamId, offense, combo]() {
                if (context_.busy()) return;
                auto found = context_.data().teams.find(teamId);
                if (found == context_.data().teams.end()) return;
                if (offense) found->second.tactics.offense = static_cast<OffenseTactic>(combo->currentData().toInt());
                else found->second.tactics.defense = static_cast<DefenseTactic>(combo->currentData().toInt());
                if (hasSeason_ || hasPlayoffs_) stale_ = true;
                refreshStatus();
            });
            tacticCombos_.append(combo);
            return combo;
        };
        tacticsTable_->setCellWidget(row, 1, makeCombo(true));
        tacticsTable_->setCellWidget(row, 2, makeCombo(false));
    }
    tacticsTable_->setRowHeight(0, 30);
}

void SeasonPage::refreshTeamFilters()
{
    const auto fill = [this](QComboBox* combo) {
        const QString previous = combo->currentData().toString();
        combo->blockSignals(true);
        combo->clear();
        combo->addItem(QStringLiteral("全部球队"), QString());
        std::vector<QString> names;
        for (const auto& entry : maps_.teamNames) names.push_back(entry.second);
        std::sort(names.begin(), names.end());
        for (const QString& name : names) combo->addItem(name, name);
        const int index = combo->findData(previous);
        combo->setCurrentIndex(index >= 0 ? index : 0);
        combo->blockSignals(false);
    };
    fill(playerFilter_);
    fill(scheduleFilter_);
}

void SeasonPage::refreshStatus()
{
    QString text;
    if (!context_.hasData())
    {
        text = QStringLiteral("尚未载入球队数据。");
    }
    else if (!hasSeason_)
    {
        text = QStringLiteral("尚未模拟。设置回合数和种子后点击“模拟常规赛”。");
    }
    else if (season_.games.empty())
    {
        text = QStringLiteral("模拟完成，但赛季结果为空，没有可显示的比赛。");
    }
    else
    {
        text = QStringLiteral("常规赛已完成：%1 支球队，%2 场比赛。").arg(season_.teamStats.size()).arg(season_.games.size());
        if (hasPlayoffs_)
        {
            const auto champion = maps_.teamNames.find(playoffs_.championTeamId);
            text += QStringLiteral(" 季后赛总冠军：%1。")
                        .arg(champion != maps_.teamNames.end() ? champion->second : QStringLiteral("—"));
        }
        else
        {
            text += QStringLiteral(" 可以继续模拟季后赛。");
        }
    }
    if (stale_ && (hasSeason_ || hasPlayoffs_))
    {
        text += QStringLiteral(" 注意：球队数据在模拟之后被改动过，现有结果对应改动前的阵容和战术。");
    }
    statusLabel_->setText(text);
}

// ==================== 模拟流程 ====================
void SeasonPage::simulateSeason()
{
    if (!context_.hasData() || context_.busy()) return;
    const int rounds = roundsSpin_->value();
    const unsigned int seed = static_cast<unsigned int>(seedSpin_->value());
    auto result = std::make_shared<SeasonResult>();

    context_.runTask(
        QStringLiteral("常规赛模拟"),
        [this, rounds, seed, result]() {
            std::mt19937 engine(seed);
            *result = SimulateSeason(context_.data().teams, rounds, engine);
        },
        [this, result](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("模拟失败：%1").arg(error));
                return;
            }
            season_ = std::move(*result);
            hasSeason_ = true;
            hasPlayoffs_ = false;
            playoffs_ = PlayoffResult{};
            stale_ = false;
            // 名单对照表在界面线程重建，展示用的文字都来自这份快照。
            maps_ = ui::buildRosterMaps(context_.data().teams);
            standings_ = ui::buildStandings(season_, maps_);
            playerRows_ = ui::buildPlayerRows(season_, maps_);
            refreshTeamFilters();
            showSeason();
            showPlayoffs();
            refreshStatus();
            setBusy(context_.busy());
        });
}

void SeasonPage::simulatePlayoffs()
{
    if (!hasSeason_ || context_.busy()) return;
    const int rounds = roundsSpin_->value();
    // 季后赛换一颗种子，避免和常规赛使用同一串随机数。
    const unsigned int seed = static_cast<unsigned int>(seedSpin_->value()) + 1u;
    auto result = std::make_shared<PlayoffResult>();

    context_.runTask(
        QStringLiteral("季后赛模拟"),
        [this, rounds, seed, result]() {
            std::mt19937 engine(seed);
            *result = SimulatePlayoffs(season_, context_.data().teams, rounds, engine);
        },
        [this, result](const QString& error) {
            if (!error.isEmpty())
            {
                statusLabel_->setText(QStringLiteral("季后赛模拟失败：%1").arg(error));
                return;
            }
            playoffs_ = std::move(*result);
            hasPlayoffs_ = true;
            showPlayoffs();
            refreshStatus();
            setBusy(context_.busy());
        });
}

void SeasonPage::clearResults()
{
    hasSeason_ = false;
    hasPlayoffs_ = false;
    stale_ = false;
    season_ = SeasonResult{};
    playoffs_ = PlayoffResult{};
    standings_.clear();
    playerRows_.clear();
    ui::clearTable(standingsTable_);
    ui::clearTable(playerTable_);
    ui::clearTable(scheduleTable_);
    showPlayoffs();
    refreshStatus();
    setBusy(context_.busy());
}

// ==================== 结果展示 ====================
void SeasonPage::showSeason()
{
    ui::fillStandingsTable(standingsTable_, standings_);
    fillPlayerTable();
    fillSchedule();
}

void SeasonPage::fillPlayerTable()
{
    ui::fillPlayerTable(playerTable_, playerRows_, playerFilter_->currentData().toString());
}

void SeasonPage::fillSchedule()
{
    const QString filter = scheduleFilter_->currentData().toString();
    ui::clearTable(scheduleTable_);

    auto nameOf = [this](int teamId) {
        const auto found = maps_.teamNames.find(teamId);
        return found != maps_.teamNames.end() ? found->second : QStringLiteral("球队 %1").arg(teamId);
    };

    std::vector<const SeasonGame*> games;
    for (const SeasonGame& game : season_.games)
    {
        if (!filter.isEmpty() && nameOf(game.homeTeamId) != filter && nameOf(game.awayTeamId) != filter) continue;
        games.push_back(&game);
    }

    scheduleTable_->setRowCount(static_cast<int>(games.size()));
    for (int row = 0; row < static_cast<int>(games.size()); ++row)
    {
        const SeasonGame& game = *games[static_cast<std::size_t>(row)];
        const bool homeWon = game.score.firstPoints > game.score.secondPoints;
        scheduleTable_->setItem(row, 0, ui::numberItem(row + 1));
        scheduleTable_->setItem(row, 1, ui::textItem(nameOf(game.homeTeamId)));
        scheduleTable_->setItem(row, 2, ui::numberItem(game.score.firstPoints));
        scheduleTable_->setItem(row, 3, ui::numberItem(game.score.secondPoints));
        scheduleTable_->setItem(row, 4, ui::textItem(nameOf(game.awayTeamId)));
        scheduleTable_->setItem(row, 5, ui::textItem(homeWon ? QStringLiteral("主队胜") : QStringLiteral("客队胜")));
    }
    ui::syncHeaderAlignment(scheduleTable_);
}

void SeasonPage::showPlayoffs()
{
    ui::clearTable(seriesTable_);
    ui::clearTable(seriesGamesTable_);
    if (!hasPlayoffs_ || playoffs_.series.empty())
    {
        championLabel_->setText(hasSeason_ ? QStringLiteral("尚未模拟季后赛")
                                           : QStringLiteral("先模拟常规赛，再模拟季后赛"));
        return;
    }

    const auto champion = maps_.teamNames.find(playoffs_.championTeamId);
    championLabel_->setText(QStringLiteral("总冠军：%1（共 %2 个系列赛）")
                                .arg(champion != maps_.teamNames.end() ? champion->second : QStringLiteral("—"))
                                .arg(playoffs_.series.size()));
    ui::fillSeriesTable(seriesTable_, playoffs_, maps_);
    seriesTable_->selectRow(0);
}

void SeasonPage::showSelectedSeries()
{
    const int row = seriesTable_->currentRow();
    if (!hasPlayoffs_ || row < 0 || row >= static_cast<int>(playoffs_.series.size()))
    {
        ui::clearTable(seriesGamesTable_);
        return;
    }
    ui::fillSeriesGamesTable(seriesGamesTable_, playoffs_.series[static_cast<std::size_t>(row)], maps_);
}
