#include "main_window.h"

#include "editor_page.h"
#include "league_page.h"
#include "match_page.h"
#include "personal_page.h"
#include "season_page.h"
#include "ui_common.h"

#include <QCloseEvent>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressBar>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

namespace
{
QPixmap courtMark()
{
    QPixmap mark(80, 80);
    mark.setDevicePixelRatio(2);
    mark.fill(Qt::transparent);
    QPainter painter(&mark);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#963f28")));
    painter.drawRoundedRect(QRectF(0, 0, 40, 40), 11, 11);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(QStringLiteral("#fff5e6")), 1.3));
    painter.drawRoundedRect(QRectF(8, 10, 24, 20), 2, 2);
    painter.drawLine(QPointF(20, 10), QPointF(20, 30));
    painter.drawEllipse(QPointF(20, 20), 4, 4);
    painter.drawRect(QRectF(8, 15, 5, 10));
    painter.drawRect(QRectF(27, 15, 5, 10));
    return mark;
}
}

MainWindow::MainWindow(const QString& dataDirectory, QWidget* parent)
    : QMainWindow(parent), dataDirectory_(dataDirectory)
{
    setWindowTitle(QStringLiteral("NBA 平行赛场"));
    setWindowIcon(QIcon(courtMark()));
    resize(1420, 870);
    setMinimumSize(1080, 700);

    auto* central = new QWidget;
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(buildSidePanel());

    stack_ = new QStackedWidget;
    matchPage_ = new MatchPage(context_);
    seasonPage_ = new SeasonPage(context_);
    leaguePage_ = new LeaguePage(context_);
    personalPage_ = new PersonalPage(context_);
    editorPage_ = new EditorPage(context_);
    stack_->addWidget(matchPage_);
    stack_->addWidget(seasonPage_);
    stack_->addWidget(leaguePage_);
    stack_->addWidget(personalPage_);
    stack_->addWidget(editorPage_);
    errorPageIndex_ = stack_->addWidget(buildErrorPage());
    layout->addWidget(stack_, 1);
    setCentralWidget(central);

    statusLabel_ = new QLabel(QStringLiteral("正在载入球队数据…"));
    statusLabel_->setObjectName(QStringLiteral("StatusText"));
    statusLabel_->setContentsMargins(12, 3, 0, 3);
    progress_ = new QProgressBar;
    progress_->setRange(0, 0);  // 范围 0-0 表示无法估算进度，只显示动画。
    progress_->setFixedWidth(160);
    progress_->setVisible(false);
    statusBar()->addWidget(statusLabel_, 1);
    statusBar()->addPermanentWidget(progress_);

    connect(&context_, &AppContext::statusMessage, statusLabel_, &QLabel::setText);
    connect(&context_, &AppContext::busyChanged, this, [this](bool busy) {
        progress_->setVisible(busy);
        reloadButton_->setEnabled(!busy);
        chooseButton_->setEnabled(!busy);
    });
    connect(nav_, &QListWidget::currentRowChanged, this, &MainWindow::showPage);

    loadData(dataDirectory_);
}

// ==================== 界面搭建 ====================
QWidget* MainWindow::buildSidePanel()
{
    auto* panel = new QFrame;
    panel->setObjectName(QStringLiteral("Sidebar"));
    panel->setFixedWidth(186);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(14, 24, 14, 16);
    layout->setSpacing(10);

    auto* brandRow = new QHBoxLayout;
    brandRow->setSpacing(9);
    const QPixmap mark = courtMark();
    auto* icon = new QLabel;
    icon->setPixmap(mark);
    icon->setFixedSize(mark.deviceIndependentSize().toSize());
    brandRow->addWidget(icon);
    auto* brandText = new QVBoxLayout;
    brandText->setSpacing(1);
    auto* wordmark = new QLabel(QStringLiteral("平行赛场"));
    wordmark->setObjectName(QStringLiteral("BrandName"));
    auto* league = new QLabel(QStringLiteral("NBA"));
    league->setObjectName(QStringLiteral("Muted"));
    brandText->addWidget(wordmark);
    brandText->addWidget(league);
    brandRow->addLayout(brandText, 1);
    layout->addLayout(brandRow);
    layout->addSpacing(16);

    nav_ = new QListWidget;
    nav_->setObjectName(QStringLiteral("NavList"));
    nav_->setAccessibleName(QStringLiteral("比赛模式"));
    nav_->addItem(QStringLiteral("单场比赛"));
    nav_->addItem(QStringLiteral("常规赛"));
    nav_->addItem(QStringLiteral("联盟生涯"));
    nav_->addItem(QStringLiteral("个人生涯"));
    nav_->addItem(QStringLiteral("球员编辑"));
    nav_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    nav_->setCurrentRow(0);
    layout->addWidget(nav_, 1);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("DataCard"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 10, 12, 10);
    cardLayout->setSpacing(6);
    auto* dataTitle = new QLabel(QStringLiteral("球队数据"));
    dataTitle->setObjectName(QStringLiteral("SectionTitle"));
    cardLayout->addWidget(dataTitle);
    dataInfo_ = new QLabel;
    dataInfo_->setObjectName(QStringLiteral("Muted"));
    dataInfo_->setWordWrap(true);
    cardLayout->addWidget(dataInfo_);
    reloadButton_ = new QPushButton(QStringLiteral("重新加载"));
    chooseButton_ = new QPushButton(QStringLiteral("选择数据目录…"));
    cardLayout->addWidget(reloadButton_);
    cardLayout->addWidget(chooseButton_);
    layout->addWidget(card);

    connect(reloadButton_, &QPushButton::clicked, this, [this] { loadData(dataDirectory_); });
    connect(chooseButton_, &QPushButton::clicked, this, &MainWindow::chooseDataDirectory);
    return panel;
}

QWidget* MainWindow::buildErrorPage()
{
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("PageRoot"));
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(60, 60, 60, 60);

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 20, 24, 20);
    cardLayout->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("数据加载失败"));
    title->setObjectName(QStringLiteral("PageTitle"));
    cardLayout->addWidget(title);

    errorLabel_ = new QLabel;
    errorLabel_->setWordWrap(true);
    cardLayout->addWidget(errorLabel_);

    auto* hint = new QLabel(QStringLiteral("程序默认读取可执行文件所在目录下的 players.csv、teams.csv、"
                                           "rosters.csv 和 player_shooting.csv。可以把四张表放到该目录，"
                                           "或点击下方按钮选择其他目录。"));
    hint->setObjectName(QStringLiteral("Muted"));
    hint->setWordWrap(true);
    cardLayout->addWidget(hint);

    auto* buttonRow = new QHBoxLayout;
    auto* retry = new QPushButton(QStringLiteral("重新加载"));
    retry->setProperty("primary", true);
    auto* choose = new QPushButton(QStringLiteral("选择数据目录…"));
    buttonRow->addWidget(retry);
    buttonRow->addWidget(choose);
    buttonRow->addStretch();
    cardLayout->addLayout(buttonRow);

    layout->addWidget(card);
    layout->addStretch();

    connect(retry, &QPushButton::clicked, this, [this] { loadData(dataDirectory_); });
    connect(choose, &QPushButton::clicked, this, &MainWindow::chooseDataDirectory);
    return page;
}

// ==================== 数据与导航 ====================
void MainWindow::loadData(const QString& directory)
{
    dataDirectory_ = directory;
    const bool ok = context_.loadData(directory);
    refreshDataInfo();

    if (ok)
    {
        nav_->setEnabled(true);
        const int current = nav_->currentRow();
        showPage(current >= 0 ? current : 0);
        statusLabel_->setText(QStringLiteral("已载入 %1 支球队 · %2 名球员")
                                  .arg(context_.data().teams.size())
                                  .arg(context_.data().players.size()));
    }
    else
    {
        // 数据不可用时只显示错误页，避免各页面在空数据上继续操作。
        nav_->setEnabled(false);
        errorLabel_->setText(QStringLiteral("目录：%1\n原因：%2").arg(directory, context_.loadError()));
        stack_->setCurrentIndex(errorPageIndex_);
        statusLabel_->setText(QStringLiteral("数据加载失败：%1").arg(context_.loadError()));
    }
}

void MainWindow::chooseDataDirectory()
{
    const QString chosen = QFileDialog::getExistingDirectory(this, QStringLiteral("选择数据目录"), dataDirectory_);
    if (chosen.isEmpty()) return;
    loadData(chosen);
}

void MainWindow::refreshDataInfo()
{
    const QString directory = context_.dataDirectory();
    dataInfo_->setToolTip(directory);
    reloadButton_->setToolTip(directory);
    if (context_.hasData())
    {
        dataInfo_->setText(QStringLiteral("%1 支球队 · %2 名球员")
                               .arg(context_.data().teams.size())
                               .arg(context_.data().players.size()));
    }
    else
    {
        dataInfo_->setText(QStringLiteral("未载入数据"));
    }
}

void MainWindow::showPage(int index)
{
    if (!context_.hasData())
    {
        stack_->setCurrentIndex(errorPageIndex_);
        return;
    }
    if (index < 0 || index >= errorPageIndex_) return;
    stack_->setCurrentIndex(index);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (context_.busy())
    {
        // 引擎没有提供中断接口，任务必须跑完才能安全退出。
        QMessageBox::information(this, QStringLiteral("正在模拟"),
                                 QStringLiteral("还有模拟任务在运行，请等它完成后再关闭窗口。"));
        event->ignore();
        return;
    }
    event->accept();
}
