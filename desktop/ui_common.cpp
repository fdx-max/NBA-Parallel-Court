#include "ui_common.h"

#include "career.h"
#include "player_editor.h"
#include "score.h"

#include <QApplication>
#include <QFrame>
#include <QGuiApplication>
#include <QSettings>
#include <QStyleHints>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPalette>
#include <QPainter>
#include <QStyle>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace ui
{
namespace
{
class ScorePanel : public QFrame
{
public:
    using QFrame::QFrame;

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QFrame::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor ink = palette().color(QPalette::Mid);
        ink.setAlpha(100);
        painter.setPen(QPen(ink, 1));

        // 用实际篮球场的中线和罚球区作为浅色背景，比分和球队名由标签独立绘制。
        const QRectF floor = QRectF(rect()).adjusted(18, 14, -18, -14);
        const QPointF center = floor.center();
        const qreal laneHeight = floor.height() * 0.48;
        const qreal laneWidth = std::min(floor.width() * 0.1, 84.0);
        const qreal laneTop = center.y() - laneHeight / 2;
        painter.drawRoundedRect(floor, 7, 7);
        painter.drawLine(QPointF(center.x(), floor.top()), QPointF(center.x(), floor.bottom()));
        painter.drawEllipse(center, 31, 31);
        painter.drawRect(QRectF(floor.left(), laneTop, laneWidth, laneHeight));
        painter.drawRect(QRectF(floor.right() - laneWidth, laneTop, laneWidth, laneHeight));
        painter.drawEllipse(QPointF(floor.left() + laneWidth, center.y()), 18, 18);
        painter.drawEllipse(QPointF(floor.right() - laneWidth, center.y()), 18, 18);
    }
};

// 配色集中维护，浅色与深色主题使用同一组控件尺寸和状态。
struct ThemeColor
{
    const char* name;
    const char* light;
    const char* dark;
    QPalette::ColorRole role = QPalette::NoRole;
};

constexpr ThemeColor themeColors[] = {
    {"canvas", "#f8f5ee", "#211b18", QPalette::Window},
    {"side", "#efe8dd", "#28211d"},
    {"surface", "#fffdf8", "#2d2521", QPalette::Base},
    {"alternate", "#f7f1e8", "#332a25", QPalette::AlternateBase},
    {"line", "#e4d8ca", "#483b33"},
    {"lineStrong", "#cbbbaf", "#615047", QPalette::Mid},
    {"text", "#2b2320", "#f5eae1", QPalette::Text},
    {"muted", "#6e5e53", "#c7b2a3", QPalette::PlaceholderText},
    {"button", "#fbf7ef", "#372c26", QPalette::Button},
    {"hover", "#f0e5d8", "#46362e"},
    {"pressed", "#eadbcc", "#514036"},
    {"selected", "#f1dfd0", "#513930", QPalette::Highlight},
    {"accent", "#953f29", "#ffb895"},
    {"accentOn", "#fff9f4", "#2b1d18"},
    {"accentHover", "#7e321e", "#ffd0b8"},
    {"score", "#f2e4d1", "#372820"},
    {"scoreLine", "#ddc7ac", "#604738"},
    {"disabled", "#776d65", "#b6a395"},
    {"positive", "#2d644b", "#a0d2af"},
    {"warning", "#982d25", "#ffaaa1"},
};

QColor themeColor(const ThemeColor& color, bool dark)
{
    return QColor(QString::fromLatin1(dark ? color.dark : color.light));
}

QString themeStyleSheet(bool dark)
{
    QString style = QStringLiteral(R"(
QWidget { color:@text@; font-family:"Segoe UI", "Microsoft YaHei UI"; font-size:10pt; }
QMainWindow, QDialog, QWidget#PageRoot { background:@canvas@; }
QFrame#Sidebar { background:@side@; border-right:1px solid @line@; }
QFrame#Card { background:@surface@; border:1px solid @line@; border-radius:12px; }
QFrame#DataCard { background:@canvas@; border:1px solid @line@; border-radius:10px; }
QFrame#ScorePanel { background:@score@; border:1px solid @scoreLine@; border-radius:14px; }
QLabel#BrandName { font-size:13pt; font-weight:700; }
QLabel#PageTitle { font-size:21pt; font-weight:700; }
QLabel#SectionTitle { font-size:11pt; font-weight:700; }
QLabel#Muted, QLabel#StatusText { color:@muted@; }
QLabel#Warning { color:@warning@; }
QLabel#Good { color:@positive@; }
QLabel#ScoreValue { font-size:30pt; font-weight:700; }
QLabel#ScoreWinner { font-size:30pt; font-weight:700; color:@accent@; }
QLabel#ScoreTeam { font-size:15pt; font-weight:700; }
QLabel#ScorePhase { background:@surface@; border:1px solid @scoreLine@; border-radius:12px;
    color:@accent@; font-weight:700; padding:5px 13px; }
QLabel#BigNumber { font-size:20pt; font-weight:700; color:@accent@; }

QPushButton { background:@button@; border:1px solid @lineStrong@; border-radius:7px; padding:6px 11px; }
QPushButton:hover { background:@hover@; }
QPushButton:focus { border-color:@accent@; }
QPushButton:pressed { background:@pressed@; }
QPushButton[primary="true"] { background:@accent@; border-color:@accent@; color:@accentOn@; font-weight:700; }
QPushButton[primary="true"]:hover { background:@accentHover@; }
QPushButton[primary="true"]:focus { border:1px solid @text@; }
QPushButton[primary="true"]:pressed { background:@accentHover@; border-color:@text@; }
QPushButton:disabled, QPushButton[primary="true"]:disabled {
    background:@alternate@; border-color:@line@; color:@disabled@; }

QComboBox, QSpinBox, QLineEdit, QPlainTextEdit, QTextEdit {
    background:@surface@; border:1px solid @lineStrong@; border-radius:7px; padding:5px 8px;
    selection-background-color:@selected@; selection-color:@text@; }
QComboBox, QSpinBox { padding-right:25px; }
QComboBox:hover, QSpinBox:hover, QLineEdit:hover { border-color:@muted@; }
QComboBox:focus, QSpinBox:focus, QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus { border-color:@accent@; }
QComboBox:disabled, QSpinBox:disabled, QLineEdit:disabled { background:@alternate@; color:@disabled@; }
QComboBox::drop-down { subcontrol-origin:padding; subcontrol-position:top right; border:0; width:25px; }
QComboBox::down-arrow { image:url(:/theme/assets/caret-@icons@.png); width:16px; height:16px; }
QComboBox QAbstractItemView { background:@surface@; border:1px solid @lineStrong@;
    selection-background-color:@selected@; selection-color:@text@; padding:3px; }

QTableWidget { background:@surface@; alternate-background-color:@alternate@;
    gridline-color:@line@; border:1px solid @line@; border-radius:7px; }
QTableWidget::item { padding:3px 6px; }
QTableWidget::item:selected { background:@selected@; color:@text@; }
QHeaderView::section { background:@alternate@; color:@muted@; border:none;
    border-bottom:1px solid @line@; padding:7px 6px; font-weight:700; }
QTabWidget::pane { border:1px solid @line@; border-radius:8px; background:@surface@; top:-1px; }
QTabBar::tab { background:@alternate@; color:@muted@; padding:7px 11px;
    border:1px solid @line@; border-top-left-radius:7px; border-top-right-radius:7px; margin-right:3px; }
QTabBar::tab:selected { background:@surface@; color:@accent@; border-bottom-color:@surface@; }
QTabBar::tab:hover { color:@text@; }
QTabBar::tab:disabled { color:@disabled@; background:@canvas@; }

QListWidget, QScrollArea { background:@surface@; border:1px solid @line@; border-radius:8px; }
QListWidget::item { padding:6px 8px; }
QListWidget::item:selected { background:@selected@; color:@text@; }
QListWidget#NavList { background:@side@; border:none; }
QListWidget#NavList::item { padding:10px 11px; margin:2px 0; border:1px solid transparent;
    border-left:3px solid transparent; border-radius:8px; color:@muted@; }
QListWidget#NavList::item:hover { background:@hover@; color:@text@; }
QListWidget#NavList::item:selected { background:@surface@; color:@accent@; border-color:@line@;
    border-left:3px solid @accent@; }
QListWidget#NavList::item:disabled { color:@disabled@; background:transparent; border-color:transparent; }

QScrollBar:vertical { background:@canvas@; width:10px; margin:0; }
QScrollBar:horizontal { background:@canvas@; height:10px; margin:0; }
QScrollBar::handle { background:@lineStrong@; border-radius:5px; }
QScrollBar::handle:vertical { min-height:24px; }
QScrollBar::handle:horizontal { min-width:24px; }
QScrollBar::handle:hover { background:@muted@; }
QScrollBar::add-page, QScrollBar::sub-page { background:none; }
QScrollBar::add-line, QScrollBar::sub-line { height:0; width:0; }
QStatusBar { background:@side@; border-top:1px solid @line@; }
QStatusBar::item { border:none; }
QProgressBar { background:@line@; border:none; border-radius:4px; height:8px; text-align:center; }
QProgressBar::chunk { background:@accent@; border-radius:4px; }
QGroupBox { border:1px solid @line@; border-radius:10px; margin-top:12px; padding-top:10px; background:@surface@; }
QGroupBox::title { subcontrol-origin:margin; left:12px; padding:0 6px; color:@accent@; }
QCheckBox::indicator { width:16px; height:16px; border:1px solid @lineStrong@; border-radius:4px; background:@surface@; }
QCheckBox::indicator:checked { background:@accent@; border-color:@accent@; image:url(:/theme/assets/check-@icons@.png); }
QCheckBox::indicator:disabled { background:@alternate@; border-color:@line@; }
QSlider::groove:horizontal { background:@line@; height:6px; border-radius:3px; }
QSlider::sub-page:horizontal { background:@accent@; border-radius:3px; }
QSlider::handle:horizontal { background:@surface@; border:1px solid @lineStrong@; width:14px;
    margin:-5px 0; border-radius:7px; }
QToolTip { background:@surface@; color:@text@; border:1px solid @lineStrong@; }
QSplitter::handle { background:@canvas@; }
QSplitter::handle:hover { background:@lineStrong@; }
QMenu { background:@surface@; border:1px solid @lineStrong@; }
QMenu::item:selected { background:@selected@; }
QMessageBox { background:@surface@; }
)");
    for (const ThemeColor& color : themeColors)
    {
        const QString token = QStringLiteral("@%1@").arg(QString::fromLatin1(color.name));
        style.replace(token, QString::fromLatin1(dark ? color.dark : color.light));
    }
    style.replace(QStringLiteral("@icons@"), dark ? QStringLiteral("dark") : QStringLiteral("light"));
    return style;
}

QPalette themePalette(bool dark)
{
    QPalette palette;
    for (const ThemeColor& color : themeColors)
    {
        if (color.role != QPalette::NoRole) palette.setColor(color.role, themeColor(color, dark));
    }
    palette.setColor(QPalette::WindowText, palette.color(QPalette::Text));
    palette.setColor(QPalette::ButtonText, palette.color(QPalette::Text));
    palette.setColor(QPalette::HighlightedText, palette.color(QPalette::Text));
    palette.setColor(QPalette::ToolTipBase, palette.color(QPalette::Base));
    palette.setColor(QPalette::ToolTipText, palette.color(QPalette::Text));
    return palette;
}
}  // namespace

bool systemPrefersDark()
{
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Dark) return true;
    if (scheme == Qt::ColorScheme::Light) return false;
    // 读不到系统主题时退回注册表里的“应用使用浅色主题”开关。
    const QSettings settings(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    return settings.value(QStringLiteral("AppsUseLightTheme"), 1).toInt() == 0;
}

void applyTheme(QApplication& app, bool dark)
{
    app.setPalette(themePalette(dark));
    app.setStyleSheet(themeStyleSheet(dark));
    // 样式表按 objectName 生效，换肤后要重新抛光，否则控件会留着旧配色。
    const QWidgetList widgets = app.allWidgets();
    for (QWidget* widget : widgets)
    {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    }
}

void installSystemThemeWatcher(QApplication& app)
{
    applyTheme(app, systemPrefersDark());
    QObject::connect(app.styleHints(), &QStyleHints::colorSchemeChanged, &app,
                     [&app](Qt::ColorScheme) { applyTheme(app, systemPrefersDark()); });
}

// ==================== 表格工具 ====================
void configureTable(QTableWidget* table, const QStringList& headers)
{
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(28);
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->setWordWrap(false);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}

void configureCompactTable(QTableWidget* table, int stretchColumn)
{
    // 十五列的球员统计表按默认字号和表头内边距会超出面板，列宽被挤到看不清。
    table->setStyleSheet(QStringLiteral("QTableWidget { font-size:9pt; }"
                                         "QHeaderView::section { padding:6px 3px; }"));
    auto* header = table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(30);
    header->setSectionResizeMode(QHeaderView::ResizeToContents);
    if (stretchColumn >= 0) header->setSectionResizeMode(stretchColumn, QHeaderView::Stretch);
}

void syncHeaderAlignment(QTableWidget* table)
{
    if (!table || table->rowCount() == 0) return;
    for (int column = 0; column < table->columnCount(); ++column)
    {
        const QTableWidgetItem* sample = table->item(0, column);
        QTableWidgetItem* header = table->horizontalHeaderItem(column);
        if (!sample || !header) continue;
        int alignment = sample->textAlignment();
        if (alignment == 0) alignment = Qt::AlignLeft | Qt::AlignVCenter;
        header->setTextAlignment(alignment);
    }
}

QTableWidgetItem* textItem(const QString& text)
{
    return new QTableWidgetItem(text);
}

QTableWidgetItem* centerItem(const QString& text)
{
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    return item;
}

QTableWidgetItem* numberItem(double value, int decimals)
{
    return new SortableItem(QString::number(value, 'f', decimals), value);
}

void clearTable(QTableWidget* table)
{
    table->setRowCount(0);
    table->clearContents();
}

// ==================== 文本与枚举 ====================
QString positionShort(PlayerPosition position)
{
    static const char* const names[] = {"PG", "SG", "SF", "PF", "C"};
    const int index = static_cast<int>(position);
    if (index < 0 || index > 4) return QStringLiteral("—");
    return QString::fromLatin1(names[index]);
}

QString positionLabel(PlayerPosition position)
{
    return QString::fromStdString(PlayerPositionName(position));
}

QString offenseName(OffenseTactic tactic)
{
    return QString::fromStdString(OffenseTacticName(tactic));
}

QString defenseName(DefenseTactic tactic)
{
    return QString::fromStdString(DefenseTacticName(tactic));
}

QString offenseDescription(OffenseTactic tactic)
{
    switch (tactic)
    {
    case OffenseTactic::Inside:
        return QStringLiteral("出手偏向内线，更容易造犯规和抢前场篮板；三分减少，失误略多。克制外线贴防，被收缩护框克制");
    case OffenseTactic::Outside:
        return QStringLiteral("三分出手更多但准度略降，助攻更多；前场篮板减少，失误略多。克制收缩护框，被外线贴防克制");
    case OffenseTactic::Star:
        return QStringLiteral("让出手权重高的球员承担更多进攻；助攻减少，失误略多。克制收缩护框，被全场紧逼克制");
    default:
        return QStringLiteral("按球员档案出手，不做修正");
    }
}

QString defenseDescription(DefenseTactic tactic)
{
    switch (tactic)
    {
    case DefenseTactic::Press:
        return QStringLiteral("对手失误和被抢断更多；本队犯规增多，也容易漏出空位。克制球星单打");
    case DefenseTactic::Paint:
        return QStringLiteral("对手两分更难打进，本队防守篮板更好；对手三分更多也更准。克制内线强攻");
    case DefenseTactic::Perimeter:
        return QStringLiteral("对手三分更难打进、三分更少；对手两分更容易打进，本队犯规略多。克制外线投射");
    default:
        return QStringLiteral("不做修正");
    }
}

int pointsOf(const stats& box)
{
    return CalculatePoints(box.two_p, box.three_p, box.ft);
}

QString starterRole(std::size_t rosterIndex)
{
    return rosterIndex < 5 ? QStringLiteral("首发") : QStringLiteral("替补");
}

const std::vector<AbilityField>& abilityFields()
{
    static const std::vector<AbilityField> fields{
        {"近篮", &player::close_shot},
        {"中投", &player::mid_range_shot},
        {"三分", &player::three_point_shot},
        {"罚球", &player::free_throw_shot},
        {"控球", &player::ball_handling},
        {"外防", &player::perimeter_defense},
        {"篮板", &player::rebound_ability},
        {"体能", &player::stamina},
    };
    return fields;
}

// ==================== 记分牌 ====================
ScoreBoard::ScoreBoard(QWidget* parent) : QWidget(parent)
{
    auto* frame = new ScorePanel(this);
    frame->setObjectName(QStringLiteral("ScorePanel"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(24, 14, 24, 14);
    layout->setSpacing(6);

    auto* row = new QHBoxLayout;
    const auto addSide = [row](const QString& side, QLabel*& name, QLabel*& score) {
        auto* group = new QVBoxLayout;
        group->setSpacing(0);
        auto* label = new QLabel(side);
        label->setObjectName(QStringLiteral("Muted"));
        label->setAlignment(Qt::AlignCenter);
        name = new QLabel;
        name->setObjectName(QStringLiteral("ScoreTeam"));
        name->setAlignment(Qt::AlignCenter);
        name->setWordWrap(true);
        score = new QLabel(QStringLiteral("—"));
        score->setObjectName(QStringLiteral("ScoreValue"));
        score->setAlignment(Qt::AlignCenter);
        score->setAccessibleName(side + QStringLiteral("比分"));
        group->addWidget(label);
        group->addWidget(name);
        group->addWidget(score);
        row->addLayout(group, 1);
    };
    addSide(QStringLiteral("主队"), homeName_, homeScore_);
    phase_ = new QLabel(QStringLiteral("赛前"));
    phase_->setObjectName(QStringLiteral("ScorePhase"));
    phase_->setAlignment(Qt::AlignCenter);
    row->addWidget(phase_, 0, Qt::AlignVCenter);
    addSide(QStringLiteral("客队"), awayName_, awayScore_);

    note_ = new QLabel;
    note_->setObjectName(QStringLiteral("Muted"));
    note_->setAlignment(Qt::AlignCenter);
    note_->setWordWrap(true);

    layout->addLayout(row);
    layout->addWidget(note_);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(frame);
}

void ScoreBoard::setPreview(const QString& homeName, const QString& awayName)
{
    homeName_->setText(homeName);
    awayName_->setText(awayName);
    homeScore_->setText(QStringLiteral("—"));
    awayScore_->setText(QStringLiteral("—"));
    homeScore_->setObjectName(QStringLiteral("ScoreValue"));
    awayScore_->setObjectName(QStringLiteral("ScoreValue"));
    phase_->setText(QStringLiteral("赛前"));
    note_->hide();
    // objectName 变化后需要重新套用样式表。
    homeScore_->style()->unpolish(homeScore_);
    homeScore_->style()->polish(homeScore_);
    awayScore_->style()->unpolish(awayScore_);
    awayScore_->style()->polish(awayScore_);
}

void ScoreBoard::setResult(const QString& homeName, int homePoints,
                           const QString& awayName, int awayPoints, const QString& note)
{
    homeName_->setText(homeName);
    awayName_->setText(awayName);
    homeScore_->setText(QString::number(homePoints));
    awayScore_->setText(QString::number(awayPoints));
    const bool homeWon = homePoints > awayPoints;
    homeScore_->setObjectName(homeWon ? QStringLiteral("ScoreWinner") : QStringLiteral("ScoreValue"));
    awayScore_->setObjectName(homeWon ? QStringLiteral("ScoreValue") : QStringLiteral("ScoreWinner"));
    phase_->setText(QStringLiteral("终场"));
    note_->setText(note);
    note_->show();
    homeScore_->style()->unpolish(homeScore_);
    homeScore_->style()->polish(homeScore_);
    awayScore_->style()->unpolish(awayScore_);
    awayScore_->style()->polish(awayScore_);
}

// ==================== 赛季结果表格 ====================
RosterMaps buildRosterMaps(const std::map<int, team>& teams)
{
    RosterMaps maps;
    for (const auto& [teamId, club] : teams)
    {
        const QString clubName = QString::fromStdString(club.name);
        maps.teamNames[teamId] = clubName;
        for (const player& athlete : club.playerlist)
        {
            maps.playerTeams[athlete.id] = clubName;
            maps.playerPositions[athlete.id] = positionShort(athlete.position);
            maps.playerNames[athlete.id] = QString::fromStdString(athlete.name);
        }
    }
    return maps;
}

void fillMapsFromOffseason(const std::vector<PlayerSeasonChange>& changes, RosterMaps& maps)
{
    for (const PlayerSeasonChange& change : changes)
    {
        // 休赛期记录保留当季参赛球员的姓名，即使他随后退役或被新秀替换。
        maps.playerNames[change.playerId] = QString::fromStdString(change.name);
        const auto teamName = maps.teamNames.find(change.teamId);
        if (teamName != maps.teamNames.end()) maps.playerTeams[change.playerId] = teamName->second;
    }
}

std::vector<StandingRow> buildStandings(const SeasonResult& result, const RosterMaps& maps)
{
    std::vector<StandingRow> rows;
    const std::vector<int> ranking = RankSeasonTeams(result);
    rows.reserve(ranking.size());
    int rank = 1;
    for (int teamId : ranking)
    {
        const auto found = result.teamStats.find(teamId);
        if (found == result.teamStats.end()) continue;
        const SeasonTeamStats& record = found->second;
        const int games = record.wins + record.losses;
        StandingRow row;
        row.rank = rank++;
        row.teamId = teamId;
        const auto name = maps.teamNames.find(teamId);
        row.name = name != maps.teamNames.end() ? name->second : QStringLiteral("球队 %1").arg(teamId);
        row.wins = record.wins;
        row.losses = record.losses;
        row.totalFor = record.pointsFor;
        row.totalAgainst = record.pointsAgainst;
        if (games > 0)
        {
            row.winPercent = 100.0 * record.wins / games;
            row.pointsPerGame = static_cast<double>(record.pointsFor) / games;
            row.opponentPerGame = static_cast<double>(record.pointsAgainst) / games;
            row.difference = row.pointsPerGame - row.opponentPerGame;
        }
        rows.push_back(row);
    }
    return rows;
}

void fillStandingsTable(QTableWidget* table, const std::vector<StandingRow>& rows)
{
    // 填表期间关闭排序，避免写入某一行第一格后整行被重排。
    const bool sorting = table->isSortingEnabled();
    table->setSortingEnabled(false);
    clearTable(table);
    table->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < static_cast<int>(rows.size()); ++r)
    {
        const StandingRow& row = rows[r];
        table->setItem(r, 0, centerItem(QString::number(row.rank)));
        table->setItem(r, 1, textItem(row.name));
        table->setItem(r, 2, numberItem(row.wins));
        table->setItem(r, 3, numberItem(row.losses));
        table->setItem(r, 4, numberItem(row.winPercent, 1));
        table->setItem(r, 5, numberItem(row.pointsPerGame, 1));
        table->setItem(r, 6, numberItem(row.opponentPerGame, 1));
        table->setItem(r, 7, numberItem(row.difference, 1));
        table->setItem(r, 8, numberItem(row.totalFor));
        table->setItem(r, 9, numberItem(row.totalAgainst));
    }
    table->setSortingEnabled(sorting);
    syncHeaderAlignment(table);
}

std::vector<PlayerRow> buildPlayerRows(const SeasonResult& result, const RosterMaps& maps)
{
    std::vector<PlayerRow> rows;
    for (const auto& [playerId, seasonStats] : result.playerStats)
    {
        if (seasonStats.gamesPlayed <= 0) continue;  // 没登场的球员不参与场均计算。
        const stats& totals = seasonStats.totals;
        const double games = seasonStats.gamesPlayed;
        PlayerRow row;
        row.playerId = playerId;
        const auto name = maps.playerNames.find(playerId);
        row.name = name != maps.playerNames.end() ? name->second : QStringLiteral("球员 %1").arg(playerId);
        const auto team = maps.playerTeams.find(playerId);
        row.team = team != maps.playerTeams.end() ? team->second : QStringLiteral("—");
        const auto position = maps.playerPositions.find(playerId);
        row.position = position != maps.playerPositions.end() ? position->second : QStringLiteral("—");
        row.games = seasonStats.gamesPlayed;
        row.minutes = totals.minutes / games;
        row.points = pointsOf(totals) / games;
        row.rebounds = totals.rebound / games;
        row.assists = totals.assist / games;
        row.steals = totals.steal / games;
        row.blocks = totals.block / games;
        row.turnovers = totals.turnover / games;
        rows.push_back(row);
    }
    // 默认按场均得分从高到低排列。
    std::stable_sort(rows.begin(), rows.end(), [](const PlayerRow& a, const PlayerRow& b) {
        if (a.points != b.points) return a.points > b.points;
        return a.playerId < b.playerId;
    });
    return rows;
}

void fillPlayerTable(QTableWidget* table, const std::vector<PlayerRow>& rows, const QString& teamFilter)
{
    const bool sorting = table->isSortingEnabled();
    table->setSortingEnabled(false);
    clearTable(table);
    // 先筛出要显示的行并确定行数，再逐格填入，避免写入不存在的行。
    std::vector<const PlayerRow*> visibleRows;
    for (const PlayerRow& row : rows)
    {
        if (!teamFilter.isEmpty() && row.team != teamFilter) continue;
        visibleRows.push_back(&row);
    }
    table->setRowCount(static_cast<int>(visibleRows.size()));
    for (int visible = 0; visible < static_cast<int>(visibleRows.size()); ++visible)
    {
        const PlayerRow& row = *visibleRows[visible];
        table->setItem(visible, 0, textItem(row.name));
        table->setItem(visible, 1, textItem(row.team));
        table->setItem(visible, 2, centerItem(row.position));
        table->setItem(visible, 3, numberItem(row.games));
        table->setItem(visible, 4, numberItem(row.minutes, 1));
        table->setItem(visible, 5, numberItem(row.points, 1));
        table->setItem(visible, 6, numberItem(row.rebounds, 1));
        table->setItem(visible, 7, numberItem(row.assists, 1));
        table->setItem(visible, 8, numberItem(row.steals, 1));
        table->setItem(visible, 9, numberItem(row.blocks, 1));
        table->setItem(visible, 10, numberItem(row.turnovers, 1));
    }
    table->setSortingEnabled(sorting);
    syncHeaderAlignment(table);
}

QString playoffRoundName(int round, int totalRounds)
{
    if (totalRounds <= 1) return QStringLiteral("总决赛");
    if (round == totalRounds) return QStringLiteral("总决赛");
    if (round == totalRounds - 1) return QStringLiteral("半决赛");
    if (round == totalRounds - 2) return QStringLiteral("次轮");
    if (round == 1) return QStringLiteral("首轮");
    return QStringLiteral("第 %1 轮").arg(round);
}

void fillSeriesTable(QTableWidget* table, const PlayoffResult& playoffs, const RosterMaps& maps)
{
    clearTable(table);
    int totalRounds = 0;
    for (const PlayoffSeries& series : playoffs.series) totalRounds = std::max(totalRounds, series.round);

    auto nameOf = [&maps](int teamId) {
        const auto found = maps.teamNames.find(teamId);
        return found != maps.teamNames.end() ? found->second : QStringLiteral("球队 %1").arg(teamId);
    };

    table->setRowCount(static_cast<int>(playoffs.series.size()));
    for (int r = 0; r < static_cast<int>(playoffs.series.size()); ++r)
    {
        const PlayoffSeries& series = playoffs.series[r];
        table->setItem(r, 0, centerItem(playoffRoundName(series.round, totalRounds)));
        table->setItem(r, 1, textItem(nameOf(series.highSeedTeamId)));
        table->setItem(r, 2, textItem(nameOf(series.lowSeedTeamId)));
        table->setItem(r, 3, centerItem(QStringLiteral("%1 - %2").arg(series.highSeedWins).arg(series.lowSeedWins)));
        table->setItem(r, 4, textItem(series.winnerTeamId != 0 ? nameOf(series.winnerTeamId) : QStringLiteral("—")));
        QStringList games;
        for (const SeasonGame& game : series.games)
        {
            games << QStringLiteral("%1 %2-%3 %4")
                         .arg(nameOf(game.homeTeamId))
                         .arg(game.score.firstPoints)
                         .arg(game.score.secondPoints)
                         .arg(nameOf(game.awayTeamId));
        }
        auto* item = textItem(games.join(QStringLiteral("；")));
        item->setToolTip(games.join(QStringLiteral("\n")));
        table->setItem(r, 5, item);
    }
    syncHeaderAlignment(table);
}

void fillSeriesGamesTable(QTableWidget* table, const PlayoffSeries& series, const RosterMaps& maps)
{
    clearTable(table);
    auto nameOf = [&maps](int teamId) {
        const auto found = maps.teamNames.find(teamId);
        return found != maps.teamNames.end() ? found->second : QStringLiteral("球队 %1").arg(teamId);
    };
    table->setRowCount(static_cast<int>(series.games.size()));
    for (int r = 0; r < static_cast<int>(series.games.size()); ++r)
    {
        const SeasonGame& game = series.games[r];
        table->setItem(r, 0, centerItem(QString::number(r + 1)));
        table->setItem(r, 1, textItem(nameOf(game.homeTeamId)));
        table->setItem(r, 2, centerItem(QStringLiteral("%1 - %2").arg(game.score.firstPoints).arg(game.score.secondPoints)));
        table->setItem(r, 3, textItem(nameOf(game.awayTeamId)));
    }
    syncHeaderAlignment(table);
}
}
