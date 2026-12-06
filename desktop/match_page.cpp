#include "match_page.h"

#include <QColor>
#include <QComboBox>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <random>
#include <sstream>

namespace
{
enum MatchTab { HomeRoster, AwayRoster, HomeBoxScore, AwayBoxScore, PlayByPlay };

// 阵容表和赛后技术统计表的列标题。
// 位置和角色合成一列，十二列压到十一列，窄面板里也能完整显示。
const QStringList rosterHeaders{QStringLiteral("位置/角色"), QStringLiteral("姓名"),
                                QStringLiteral("综合"), QStringLiteral("近篮"), QStringLiteral("中投"),
                                QStringLiteral("三分"), QStringLiteral("罚球"), QStringLiteral("控球"),
                                QStringLiteral("外防"), QStringLiteral("篮板"), QStringLiteral("体能")};
// 篮板一列写成“总数 (前场/后场)”，省下两列宽度，避免表格超出面板。
// 首发或替补角色在阵容表里已经看过，这里把角色放进球员名的提示，表格少一列。
const QStringList boxHeaders{QStringLiteral("球员"), QStringLiteral("上场"),
                             QStringLiteral("得分"), QStringLiteral("两分"), QStringLiteral("三分"),
                             QStringLiteral("罚球"), QStringLiteral("篮板"), QStringLiteral("助攻"),
                             QStringLiteral("抢断"), QStringLiteral("盖帽"), QStringLiteral("失误")};

void fillTacticCombo(QComboBox* combo, bool offense)
{
    combo->clear();
    if (offense)
    {
        for (int i = 0; i < 4; ++i)
        {
            const auto tactic = static_cast<OffenseTactic>(i);
            combo->addItem(ui::offenseName(tactic), i);
            combo->setItemData(i, ui::offenseDescription(tactic), Qt::ToolTipRole);
        }
    }
    else
    {
        for (int i = 0; i < 4; ++i)
        {
            const auto tactic = static_cast<DefenseTactic>(i);
            combo->addItem(ui::defenseName(tactic), i);
            combo->setItemData(i, ui::defenseDescription(tactic), Qt::ToolTipRole);
        }
    }
}
}

int MatchPage::TeamPanel::teamId() const
{
    return team->currentData().toInt();
}

Tactics MatchPage::TeamPanel::tactics() const
{
    Tactics value;
    value.offense = static_cast<OffenseTactic>(offense->currentData().toInt());
    value.defense = static_cast<DefenseTactic>(defense->currentData().toInt());
    return value;
}

MatchPage::MatchPage(AppContext& context, QWidget* parent) : QWidget(parent), context_(context)
{
    setObjectName(QStringLiteral("PageRoot"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 18);
    root->setSpacing(14);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("单场比赛"));
    title->setObjectName(QStringLiteral("PageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch();
    root->addLayout(titleRow);

    scoreBoard_ = new ui::ScoreBoard;
    root->addWidget(scoreBoard_);

    // 比分在上方。下方可以拖动分隔线，为赛前名单或赛后统计留更多空间。
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(10);

    auto* leftWidget = new QWidget;
    auto* left = new QVBoxLayout(leftWidget);
    left->setContentsMargins(0, 0, 0, 0);
    left->addWidget(buildSetupCard());
    left->addStretch();

    splitter->addWidget(leftWidget);
    splitter->addWidget(buildDetailsCard());
    splitter->setSizes({328, 790});
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(&context_, &AppContext::dataChanged, this, &MatchPage::reloadFromData);
    connect(&context_, &AppContext::busyChanged, this, &MatchPage::setBusy);

    reloadFromData();
    setBusy(context_.busy());
}

// ==================== 界面搭建 ====================
QWidget* MatchPage::buildSetupCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto* heading = new QLabel(QStringLiteral("对阵与战术"));
    heading->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(heading);

    home_.team = new QComboBox;
    away_.team = new QComboBox;
    auto* controls = new QGridLayout;
    controls->setHorizontalSpacing(10);
    controls->setVerticalSpacing(4);
    controls->setColumnStretch(0, 1);
    controls->setColumnStretch(1, 1);
    const auto addField = [controls](int row, int column, const QString& title,
                                     QWidget* field, const QString& accessibleName) {
        auto* label = new QLabel(title);
        label->setObjectName(QStringLiteral("Muted"));
        label->setBuddy(field);
        field->setAccessibleName(accessibleName);
        controls->addWidget(label, row, column);
        controls->addWidget(field, row + 1, column);
    };
    const auto addTeamFields = [&addField](TeamPanel& panel, int column, const QString& side) {
        panel.team->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        panel.team->setMinimumContentsLength(11);
        addField(0, column, side, panel.team, side);
        panel.offense = new QComboBox;
        fillTacticCombo(panel.offense, true);
        addField(2, column, QStringLiteral("进攻"), panel.offense, side + QStringLiteral("进攻"));
        panel.defense = new QComboBox;
        fillTacticCombo(panel.defense, false);
        addField(4, column, QStringLiteral("防守"), panel.defense, side + QStringLiteral("防守"));
    };
    addTeamFields(home_, 0, QStringLiteral("主队"));
    addTeamFields(away_, 1, QStringLiteral("客队"));

    roundsSpin_ = new QSpinBox;
    roundsSpin_->setRange(1, 2000);
    roundsSpin_->setValue(nba::defaultRounds);
    roundsSpin_->setToolTip(QStringLiteral("每轮双方各进攻一次，115 轮接近一场完整比赛"));
    seedSpin_ = new QSpinBox;
    seedSpin_->setRange(0, 999999999);
    seedSpin_->setValue(42);
    seedSpin_->setToolTip(QStringLiteral("同一种子、同一套阵容和战术会得到同一场比赛"));
    addField(6, 0, QStringLiteral("常规回合数"), roundsSpin_, QStringLiteral("常规时间回合数"));
    addField(6, 1, QStringLiteral("随机种子"), seedSpin_, QStringLiteral("随机种子"));
    layout->addLayout(controls);

    startButton_ = new QPushButton(QStringLiteral("开始比赛"));
    startButton_->setProperty("primary", true);
    rematchButton_ = new QPushButton(QStringLiteral("换种子重赛"));
    rematchButton_->setToolTip(QStringLiteral("沿用当前对阵与战术，生成新的随机种子"));
    clearButton_ = new QPushButton(QStringLiteral("清空结果"));
    swapButton_ = new QPushButton(QStringLiteral("交换主客"));
    auto* buttonRow = new QHBoxLayout;
    buttonRow->addWidget(swapButton_, 1);
    buttonRow->addWidget(startButton_, 1);
    layout->addLayout(buttonRow);
    auto* resultActions = new QHBoxLayout;
    resultActions->addWidget(clearButton_, 1);
    resultActions->addWidget(rematchButton_, 1);
    layout->addLayout(resultActions);

    warningLabel_ = new QLabel;
    warningLabel_->setObjectName(QStringLiteral("Warning"));
    warningLabel_->setWordWrap(true);
    warningLabel_->setVisible(false);
    layout->addWidget(warningLabel_);

    connect(home_.team, &QComboBox::currentIndexChanged, this, [this] {
        clearResult();
        refreshRoster(home_, HomeRoster, QStringLiteral("主队阵容"));
        refreshValidation();
    });
    connect(away_.team, &QComboBox::currentIndexChanged, this, [this] {
        clearResult();
        refreshRoster(away_, AwayRoster, QStringLiteral("客队阵容"));
        refreshValidation();
    });
    connect(swapButton_, &QPushButton::clicked, this, &MatchPage::swapTeams);
    connect(startButton_, &QPushButton::clicked, this, [this] { startMatch(false); });
    connect(rematchButton_, &QPushButton::clicked, this, [this] { startMatch(true); });
    connect(clearButton_, &QPushButton::clicked, this, &MatchPage::clearResult);
    connect(roundsSpin_, &QSpinBox::valueChanged, this, &MatchPage::refreshValidation);

    QWidget::setTabOrder(home_.team, away_.team);
    QWidget::setTabOrder(away_.team, home_.offense);
    QWidget::setTabOrder(home_.offense, away_.offense);
    QWidget::setTabOrder(away_.offense, home_.defense);
    QWidget::setTabOrder(home_.defense, away_.defense);
    QWidget::setTabOrder(away_.defense, roundsSpin_);

    return card;
}

QWidget* MatchPage::buildDetailsCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    auto* heading = new QLabel(QStringLiteral("阵容与技术统计"));
    heading->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(heading);
    detailsTabs_ = new QTabWidget;
    detailsTabs_->setAccessibleName(QStringLiteral("阵容与比赛结果"));

    const auto addRosterTab = [this](TeamPanel& panel, const QString& title) {
        panel.roster = new QTableWidget;
        ui::configureTable(panel.roster, rosterHeaders);
        ui::configureCompactTable(panel.roster, 1);
        detailsTabs_->addTab(panel.roster, title);
    };
    addRosterTab(home_, QStringLiteral("主队阵容"));
    addRosterTab(away_, QStringLiteral("客队阵容"));

    const auto makeBoxTable = [] {
        auto* table = new QTableWidget;
        ui::configureTable(table, boxHeaders);
        ui::configureCompactTable(table, 0);
        return table;
    };
    homeBox_ = makeBoxTable();
    awayBox_ = makeBoxTable();
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono(QStringLiteral("Consolas"));
    mono.setStyleHint(QFont::Monospace);
    logView_->setFont(mono);
    logView_->setPlaceholderText(QStringLiteral("比赛过程会显示在这里。"));

    detailsTabs_->addTab(homeBox_, QStringLiteral("主队数据"));
    detailsTabs_->addTab(awayBox_, QStringLiteral("客队数据"));
    detailsTabs_->addTab(logView_, QStringLiteral("比赛过程"));
    layout->addWidget(detailsTabs_, 1);

    resultNote_ = new QLabel;
    resultNote_->setObjectName(QStringLiteral("Muted"));
    resultNote_->setWordWrap(true);
    layout->addWidget(resultNote_);
    return card;
}

// ==================== 数据刷新 ====================
void MatchPage::populateTeamCombo(QComboBox* combo, int preferredId)
{
    const int previous = combo->currentData().isValid() ? combo->currentData().toInt() : preferredId;
    combo->blockSignals(true);
    combo->clear();
    if (context_.hasData())
    {
        for (const auto& [teamId, club] : context_.data().teams)
        {
            combo->addItem(QString::fromStdString(club.name), teamId);
        }
        const int index = combo->findData(previous);
        combo->setCurrentIndex(index >= 0 ? index : 0);
    }
    combo->blockSignals(false);
}

void MatchPage::reloadFromData()
{
    populateTeamCombo(home_.team, 1);
    populateTeamCombo(away_.team, 2);
    // 默认让客队避开主队，省去一次手动调整。
    if (context_.hasData() && home_.teamId() == away_.teamId() && away_.team->count() > 1)
    {
        const int next = (away_.team->currentIndex() + 1) % away_.team->count();
        away_.team->setCurrentIndex(next);
    }
    clearResult();
    refreshRoster(home_, HomeRoster, QStringLiteral("主队阵容"));
    refreshRoster(away_, AwayRoster, QStringLiteral("客队阵容"));
    refreshValidation();
    // 数据是同步载入的，载入完成只会触发本函数；必须在这里按新状态重新启用控件，
    // 否则构造阶段因“还没有数据”被关掉的球队下拉框会一直保持禁用。
    setBusy(context_.busy());
}

void MatchPage::refreshRoster(TeamPanel& panel, int tabIndex, const QString& sideLabel)
{
    ui::clearTable(panel.roster);
    detailsTabs_->setTabToolTip(tabIndex, sideLabel);
    if (!context_.hasData()) return;

    const int teamId = panel.teamId();
    const auto found = context_.data().teams.find(teamId);
    if (found == context_.data().teams.end()) return;
    const team& club = found->second;
    detailsTabs_->setTabToolTip(tabIndex, QStringLiteral("%1 · %2（%3 人）")
                                             .arg(sideLabel, QString::fromStdString(club.name))
                                             .arg(club.playerlist.size()));

    panel.roster->setRowCount(static_cast<int>(club.playerlist.size()));
    for (int row = 0; row < static_cast<int>(club.playerlist.size()); ++row)
    {
        const player& athlete = club.playerlist[static_cast<std::size_t>(row)];
        panel.roster->setItem(row, 0, ui::centerItem(QStringLiteral("%1 %2")
                                                        .arg(ui::positionShort(athlete.position),
                                                             ui::starterRole(static_cast<std::size_t>(row)))));
        auto* nameItem = ui::textItem(QString::fromStdString(athlete.name));
        nameItem->setToolTip(QStringLiteral("%1\nID %2 ｜ 身高 %3 cm ｜ 体重 %4 kg%5")
                                 .arg(nameItem->text())
                                 .arg(athlete.id)
                                 .arg(athlete.height_cm)
                                 .arg(athlete.weight_kg)
                                 .arg(athlete.season > 0
                                          ? QStringLiteral(" ｜ 历史赛季 %1").arg(athlete.season)
                                          : QStringLiteral(" ｜ 自建或新秀球员")));
        panel.roster->setItem(row, 1, nameItem);
        panel.roster->setItem(row, 2, ui::numberItem(athlete.GetOverallRating()));
        const auto& fields = ui::abilityFields();
        for (int i = 0; i < static_cast<int>(fields.size()); ++i)
        {
            panel.roster->setItem(row, 3 + i, ui::numberItem(athlete.*fields[static_cast<std::size_t>(i)].value));
        }
        // 能力值居中，表头由 syncHeaderAlignment 跟着对齐。
        for (int column = 2; column < panel.roster->columnCount(); ++column)
        {
            if (auto* item = panel.roster->item(row, column)) item->setTextAlignment(Qt::AlignCenter);
        }
    }
    ui::syncHeaderAlignment(panel.roster);
}

void MatchPage::refreshValidation()
{
    QString warning;
    if (!context_.hasData())
    {
        warning = QStringLiteral("尚未载入球队数据。");
    }
    else if (home_.teamId() == away_.teamId())
    {
        warning = QStringLiteral("主队和客队不能是同一支球队，请更换其中一方。");
    }
    else if (roundsSpin_->value() <= 0)
    {
        warning = QStringLiteral("回合数必须大于 0。");
    }

    warningLabel_->setVisible(!warning.isEmpty());
    warningLabel_->setText(warning);
    const bool canStart = warning.isEmpty() && !context_.busy();
    startButton_->setEnabled(canStart);
    rematchButton_->setEnabled(canStart && hasResult_);
    swapButton_->setEnabled(context_.hasData() && !context_.busy());
    clearButton_->setEnabled(hasResult_ && !context_.busy());
}

void MatchPage::setBusy(bool busy)
{
    // 模拟期间只锁住会发起任务或改动设置的控件，其余区域仍可浏览。
    home_.team->setEnabled(!busy && context_.hasData());
    away_.team->setEnabled(!busy && context_.hasData());
    home_.offense->setEnabled(!busy);
    home_.defense->setEnabled(!busy);
    away_.offense->setEnabled(!busy);
    away_.defense->setEnabled(!busy);
    roundsSpin_->setEnabled(!busy);
    seedSpin_->setEnabled(!busy);
    refreshValidation();
}

// ==================== 比赛流程 ====================
std::vector<MatchPage::ResultPlayer> MatchPage::snapshotRoster(int teamId) const
{
    std::vector<ResultPlayer> players;
    const auto found = context_.data().teams.find(teamId);
    if (found == context_.data().teams.end()) return players;
    const team& club = found->second;
    players.reserve(club.playerlist.size());
    for (std::size_t i = 0; i < club.playerlist.size(); ++i)
    {
        const player& athlete = club.playerlist[i];
        ResultPlayer entry;
        entry.id = athlete.id;
        entry.name = QString::fromStdString(athlete.name);
        entry.position = ui::positionShort(athlete.position);
        entry.starter = i < 5;
        players.push_back(entry);
    }
    return players;
}

void MatchPage::swapTeams()
{
    const int homeIndex = home_.team->currentIndex();
    const int awayIndex = away_.team->currentIndex();
    home_.team->blockSignals(true);
    away_.team->blockSignals(true);
    home_.team->setCurrentIndex(awayIndex);
    away_.team->setCurrentIndex(homeIndex);
    home_.team->blockSignals(false);
    away_.team->blockSignals(false);

    // 战术随球队一起对调，保持“球队 + 战术”的组合不变。
    const int homeOffense = home_.offense->currentIndex();
    const int homeDefense = home_.defense->currentIndex();
    home_.offense->setCurrentIndex(away_.offense->currentIndex());
    home_.defense->setCurrentIndex(away_.defense->currentIndex());
    away_.offense->setCurrentIndex(homeOffense);
    away_.defense->setCurrentIndex(homeDefense);

    clearResult();
    refreshRoster(home_, HomeRoster, QStringLiteral("主队阵容"));
    refreshRoster(away_, AwayRoster, QStringLiteral("客队阵容"));
    refreshValidation();
}

void MatchPage::startMatch(bool useNewSeed)
{
    if (!context_.hasData() || context_.busy()) return;
    if (home_.teamId() == away_.teamId())
    {
        refreshValidation();
        return;
    }

    nba::MatchRequest request;
    request.homeTeamId = home_.teamId();
    request.awayTeamId = away_.teamId();
    request.homeTactics = home_.tactics();
    request.awayTactics = away_.tactics();
    request.rounds = roundsSpin_->value();

    if (useNewSeed)
    {
        // 抽取不同的种子并写回输入框，让这场重赛也能用“开始比赛”复现。
        const int next = QRandomGenerator::global()->bounded(seedSpin_->maximum());
        seedSpin_->setValue(next >= seedSpin_->value() ? next + 1 : next);
    }
    const auto seed = static_cast<unsigned int>(seedSpin_->value());

    // 名单和战术在界面线程先取好，赛后展示不再依赖可能变化的引擎数据。
    auto snapshot = std::make_shared<MatchSnapshot>();
    snapshot->homeId = request.homeTeamId;
    snapshot->awayId = request.awayTeamId;
    snapshot->homeName = home_.team->currentText();
    snapshot->awayName = away_.team->currentText();
    snapshot->homeTactics = request.homeTactics;
    snapshot->awayTactics = request.awayTactics;
    snapshot->rounds = request.rounds;
    snapshot->seed = seed;
    snapshot->homePlayers = snapshotRoster(request.homeTeamId);
    snapshot->awayPlayers = snapshotRoster(request.awayTeamId);

    context_.runTask(
        QStringLiteral("单场比赛模拟"),
        [this, request, seed, snapshot]() {
            std::mt19937 engine(seed);
            std::ostringstream log;
            snapshot->result = nba::SimulateMatch(context_.data(), request, engine, &log);
            snapshot->log = QString::fromStdString(log.str());
        },
        [this, snapshot](const QString& error) {
            if (!error.isEmpty())
            {
                warningLabel_->setVisible(true);
                warningLabel_->setText(QStringLiteral("模拟失败：%1").arg(error));
                return;
            }
            last_ = *snapshot;
            hasResult_ = true;
            warningLabel_->setVisible(false);
            showResult();
            refreshValidation();
        });
}

void MatchPage::fillBoxScore(QTableWidget* table, const std::vector<nba::PlayerGameStats>& players,
                             const std::vector<ResultPlayer>& info)
{
    ui::clearTable(table);
    if (players.empty())
    {
        table->setRowCount(0);
        return;
    }

    table->setRowCount(static_cast<int>(players.size()) + 1);
    stats totals{};
    for (int row = 0; row < static_cast<int>(players.size()); ++row)
    {
        const stats& box = players[static_cast<std::size_t>(row)].boxScore;
        const bool played = box.playedInGame;
        const QString name = row < static_cast<int>(info.size())
                                 ? info[static_cast<std::size_t>(row)].name
                                 : QStringLiteral("球员 %1").arg(players[static_cast<std::size_t>(row)].playerId);
        const QString role = row < static_cast<int>(info.size())
                                 ? (info[static_cast<std::size_t>(row)].starter ? QStringLiteral("首发")
                                                                                : QStringLiteral("替补"))
                                 : QStringLiteral("—");
        const QString position = row < static_cast<int>(info.size())
                                     ? info[static_cast<std::size_t>(row)].position
                                     : QStringLiteral("—");

        auto* nameItem = ui::textItem(name);
        nameItem->setToolTip(QStringLiteral("%1 ｜ %2 ｜ %3").arg(position, role, played ? QStringLiteral("已登场")
                                                                                      : QStringLiteral("未上场")));
        table->setItem(row, 0, nameItem);
        table->setItem(row, 1, played ? ui::numberItem(box.minutes, 1) : ui::centerItem(QStringLiteral("未上场")));
        table->setItem(row, 2, ui::numberItem(ui::pointsOf(box)));
        table->setItem(row, 3, ui::numberItem(box.two_p));
        table->setItem(row, 4, ui::numberItem(box.three_p));
        table->setItem(row, 5, ui::numberItem(box.ft));
        table->setItem(row, 6, new ui::SortableItem(QStringLiteral("%1 (%2/%3)")
                                                        .arg(box.rebound)
                                                        .arg(box.front_rebound)
                                                        .arg(box.back_rebound),
                                                    box.rebound));
        table->setItem(row, 7, ui::numberItem(box.assist));
        table->setItem(row, 8, ui::numberItem(box.steal));
        table->setItem(row, 9, ui::numberItem(box.block));
        table->setItem(row, 10, ui::numberItem(box.turnover));
        for (int column = 1; column < table->columnCount(); ++column)
        {
            if (auto* item = table->item(row, column)) item->setTextAlignment(Qt::AlignCenter);
        }

        if (!played)
        {
            // 未上场的球员整行用灰色显示，和上场但数据为零的情况区分开。
            for (int column = 0; column < table->columnCount(); ++column)
            {
                if (auto* item = table->item(row, column)) item->setForeground(QColor("#5c6478"));
            }
        }

        totals.two_p += box.two_p;
        totals.three_p += box.three_p;
        totals.ft += box.ft;
        totals.front_rebound += box.front_rebound;
        totals.back_rebound += box.back_rebound;
        totals.rebound += box.rebound;
        totals.assist += box.assist;
        totals.steal += box.steal;
        totals.block += box.block;
        totals.turnover += box.turnover;
        totals.minutes += box.minutes;
    }

    const int lastRow = static_cast<int>(players.size());
    QFont bold = table->font();
    bold.setBold(true);
    const auto setTotal = [&](int column, const QString& text, double value) {
        auto* item = new ui::SortableItem(text, value);
        item->setFont(bold);
        table->setItem(lastRow, column, item);
    };
    setTotal(0, QStringLiteral("全队合计"), 0);
    setTotal(1, QString::number(totals.minutes, 'f', 1), totals.minutes);
    setTotal(2, QString::number(ui::pointsOf(totals)), ui::pointsOf(totals));
    setTotal(3, QString::number(totals.two_p), totals.two_p);
    setTotal(4, QString::number(totals.three_p), totals.three_p);
    setTotal(5, QString::number(totals.ft), totals.ft);
    setTotal(6, QStringLiteral("%1 (%2/%3)")
                    .arg(totals.rebound)
                    .arg(totals.front_rebound)
                    .arg(totals.back_rebound),
             totals.rebound);
    setTotal(7, QString::number(totals.assist), totals.assist);
    setTotal(8, QString::number(totals.steal), totals.steal);
    setTotal(9, QString::number(totals.block), totals.block);
    setTotal(10, QString::number(totals.turnover), totals.turnover);
    for (int column = 1; column < table->columnCount(); ++column)
    {
        if (auto* item = table->item(lastRow, column)) item->setTextAlignment(Qt::AlignCenter);
    }
    ui::syncHeaderAlignment(table);
}

void MatchPage::showResult()
{
    const nba::MatchResult& result = last_.result;
    if (result.homePlayers.empty() && result.awayPlayers.empty())
    {
        clearResult();
        resultNote_->setText(QStringLiteral("模拟完成，但比赛结果为空，没有可显示的数据。"));
        resultNote_->show();
        return;
    }

    scoreBoard_->setResult(last_.homeName, result.score.firstPoints,
                           last_.awayName, result.score.secondPoints,
                           QStringLiteral("随机种子 %1 ｜ %2 回合 ｜ %3 进攻 %4 / 防守 %5 ｜ %6 进攻 %7 / 防守 %8")
                               .arg(last_.seed)
                               .arg(last_.rounds)
                               .arg(last_.homeName, ui::offenseName(last_.homeTactics.offense),
                                    ui::defenseName(last_.homeTactics.defense))
                               .arg(last_.awayName, ui::offenseName(last_.awayTactics.offense),
                                    ui::defenseName(last_.awayTactics.defense)));

    fillBoxScore(homeBox_, result.homePlayers, last_.homePlayers);
    fillBoxScore(awayBox_, result.awayPlayers, last_.awayPlayers);
    logView_->setPlainText(last_.log);
    detailsTabs_->setTabToolTip(HomeBoxScore, last_.homeName);
    detailsTabs_->setTabToolTip(AwayBoxScore, last_.awayName);
    for (int tab = HomeBoxScore; tab <= PlayByPlay; ++tab)
    {
        detailsTabs_->setTabEnabled(tab, true);
    }
    detailsTabs_->setCurrentIndex(HomeBoxScore);

    const QString winner = result.score.firstPoints > result.score.secondPoints ? last_.homeName : last_.awayName;
    resultNote_->setText(QStringLiteral("%1 以 %2 : %3 战胜 %4。")
                             .arg(winner)
                             .arg(std::max(result.score.firstPoints, result.score.secondPoints))
                             .arg(std::min(result.score.firstPoints, result.score.secondPoints))
                             .arg(winner == last_.homeName ? last_.awayName : last_.homeName));
    resultNote_->show();
}

void MatchPage::clearResult()
{
    hasResult_ = false;
    last_ = MatchSnapshot{};
    scoreBoard_->setPreview(home_.team->currentText(), away_.team->currentText());
    ui::clearTable(homeBox_);
    ui::clearTable(awayBox_);
    logView_->clear();
    if (detailsTabs_->currentIndex() >= HomeBoxScore) detailsTabs_->setCurrentIndex(HomeRoster);
    for (int tab = HomeBoxScore; tab <= PlayByPlay; ++tab)
    {
        detailsTabs_->setTabEnabled(tab, false);
    }
    detailsTabs_->setTabToolTip(HomeBoxScore, QString());
    detailsTabs_->setTabToolTip(AwayBoxScore, QString());
    resultNote_->clear();
    resultNote_->hide();
    refreshValidation();
}
