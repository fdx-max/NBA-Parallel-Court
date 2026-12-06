#include "editor_page.h"

#include "player_editor.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

#include <exception>

namespace
{
const QStringList rosterHeaders{QStringLiteral("角色"), QStringLiteral("位置"), QStringLiteral("姓名"),
                                QStringLiteral("综合"), QStringLiteral("身高"), QStringLiteral("体重")};
}

EditorPage::EditorPage(AppContext& context, QWidget* parent) : QWidget(parent), context_(context)
{
    setObjectName(QStringLiteral("PageRoot"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(12);

    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel(QStringLiteral("球员编辑"));
    title->setObjectName(QStringLiteral("PageTitle"));
    titleRow->addWidget(title);
    titleRow->addStretch();
    root->addLayout(titleRow);

    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    body->addWidget(buildRosterCard(), 4);
    body->addWidget(buildFormCard(), 6);
    root->addLayout(body, 1);

    connect(&context_, &AppContext::dataChanged, this, &EditorPage::reloadFromData);
    connect(&context_, &AppContext::busyChanged, this, &EditorPage::setBusy);

    reloadFromData();
    setBusy(context_.busy());
}

// ==================== 界面搭建 ====================
QWidget* EditorPage::buildRosterCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto* heading = new QLabel(QStringLiteral("球队名单"));
    heading->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(heading);

    auto* teamRow = new QHBoxLayout;
    auto* teamLabel = new QLabel(QStringLiteral("选择球队"));
    teamLabel->setObjectName(QStringLiteral("Muted"));
    teamCombo_ = new QComboBox;
    teamCombo_->setMinimumWidth(200);
    teamRow->addWidget(teamLabel);
    teamRow->addWidget(teamCombo_, 1);
    layout->addLayout(teamRow);

    rosterTable_ = new QTableWidget;
    ui::configureTable(rosterTable_, rosterHeaders);
    rosterTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(rosterTable_, 1);

    newButton_ = new QPushButton(QStringLiteral("新建球员"));
    newButton_->setProperty("primary", true);
    layout->addWidget(newButton_);

    connect(teamCombo_, &QComboBox::currentIndexChanged, this, [this] {
        refreshRoster();
        if (!creating_ && rosterTable_->rowCount() > 0) loadPlayerIntoForm(0);
    });
    connect(rosterTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        if (creating_) return;
        const int row = rosterTable_->currentRow();
        if (row >= 0) loadPlayerIntoForm(row);
    });
    connect(newButton_, &QPushButton::clicked, this, &EditorPage::startNewPlayer);
    return card;
}

QWidget* EditorPage::buildFormCard()
{
    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("Card"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    modeLabel_ = new QLabel(QStringLiteral("编辑现有球员"));
    modeLabel_->setObjectName(QStringLiteral("SectionTitle"));
    layout->addWidget(modeLabel_);

    auto* basicGrid = new QGridLayout;
    basicGrid->setHorizontalSpacing(10);
    basicGrid->setVerticalSpacing(6);
    basicGrid->addWidget(new QLabel(QStringLiteral("姓名")), 0, 0);
    nameEdit_ = new QLineEdit;
    nameEdit_->setPlaceholderText(QStringLiteral("必填"));
    basicGrid->addWidget(nameEdit_, 0, 1, 1, 3);
    basicGrid->addWidget(new QLabel(QStringLiteral("位置")), 1, 0);
    positionCombo_ = new QComboBox;
    for (int i = 0; i < 5; ++i) positionCombo_->addItem(ui::positionLabel(static_cast<PlayerPosition>(i)), i);
    basicGrid->addWidget(positionCombo_, 1, 1);
    presetCheck_ = new QCheckBox(QStringLiteral("切换位置时套用位置预设"));
    presetCheck_->setChecked(true);
    presetCheck_->setToolTip(QStringLiteral("仅新建球员时生效，会重置身高、体重和八项能力"));
    basicGrid->addWidget(presetCheck_, 1, 2, 1, 2);
    basicGrid->addWidget(new QLabel(QStringLiteral("身高（厘米）")), 2, 0);
    heightSpin_ = new QSpinBox;
    heightSpin_->setRange(150, 250);
    basicGrid->addWidget(heightSpin_, 2, 1);
    basicGrid->addWidget(new QLabel(QStringLiteral("体重（千克）")), 2, 2);
    weightSpin_ = new QSpinBox;
    weightSpin_->setRange(40, 200);
    basicGrid->addWidget(weightSpin_, 2, 3);
    layout->addLayout(basicGrid);

    auto* abilityGrid = new QGridLayout;
    abilityGrid->setHorizontalSpacing(10);
    abilityGrid->setVerticalSpacing(4);
    const auto& fields = ui::abilityFields();
    for (int i = 0; i < static_cast<int>(fields.size()); ++i)
    {
        const int row = i / 2;
        const int column = (i % 2) * 3;
        auto* label = new QLabel(QString::fromUtf8(fields[static_cast<std::size_t>(i)].label));
        label->setObjectName(QStringLiteral("Muted"));
        auto* slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 99);
        auto* spin = new QSpinBox;
        spin->setRange(0, 99);
        spin->setFixedWidth(64);
        abilityGrid->addWidget(label, row, column);
        abilityGrid->addWidget(slider, row, column + 1);
        abilityGrid->addWidget(spin, row, column + 2);
        abilitySliders_.append(slider);
        abilitySpins_.append(spin);
        // 滑块和数字框保持同步，任一侧改动都刷新预算和预览。
        connect(slider, &QSlider::valueChanged, this, [this, spin](int value) {
            if (spin->value() != value) spin->setValue(value);
            updatePreview();
        });
        connect(spin, &QSpinBox::valueChanged, this, [this, slider](int value) {
            if (slider->value() != value) slider->setValue(value);
            updatePreview();
        });
    }
    layout->addLayout(abilityGrid);

    budgetLabel_ = new QLabel;
    budgetLabel_->setWordWrap(true);
    layout->addWidget(budgetLabel_);

    previewLabel_ = new QLabel;
    previewLabel_->setObjectName(QStringLiteral("Muted"));
    previewLabel_->setWordWrap(true);
    layout->addWidget(previewLabel_);

    auto* buttonRow = new QHBoxLayout;
    saveButton_ = new QPushButton(QStringLiteral("保存修改"));
    saveButton_->setProperty("primary", true);
    starterCheck_ = new QCheckBox(QStringLiteral("放入首发阵容"));
    starterCheck_->setChecked(true);
    starterCheck_->setVisible(false);
    resetButton_ = new QPushButton(QStringLiteral("还原"));
    cancelButton_ = new QPushButton(QStringLiteral("取消新建"));
    cancelButton_->setVisible(false);
    buttonRow->addWidget(saveButton_);
    buttonRow->addWidget(starterCheck_);
    buttonRow->addWidget(resetButton_);
    buttonRow->addWidget(cancelButton_);
    buttonRow->addStretch();
    layout->addLayout(buttonRow);

    messageLabel_ = new QLabel;
    messageLabel_->setWordWrap(true);
    layout->addWidget(messageLabel_);
    layout->addStretch();

    connect(positionCombo_, &QComboBox::currentIndexChanged, this, [this] {
        if (creating_ && presetCheck_->isChecked()) applyPositionPreset();
        updatePreview();
    });
    connect(nameEdit_, &QLineEdit::textChanged, this, &EditorPage::updatePreview);
    connect(heightSpin_, &QSpinBox::valueChanged, this, &EditorPage::updatePreview);
    connect(weightSpin_, &QSpinBox::valueChanged, this, &EditorPage::updatePreview);
    connect(saveButton_, &QPushButton::clicked, this, &EditorPage::save);
    connect(resetButton_, &QPushButton::clicked, this, &EditorPage::resetForm);
    connect(cancelButton_, &QPushButton::clicked, this, [this] {
        creating_ = false;
        refreshRoster();
        if (rosterTable_->rowCount() > 0) loadPlayerIntoForm(0);
        else resetForm();
    });
    return card;
}

// ==================== 数据刷新 ====================
void EditorPage::reloadFromData()
{
    populateTeams();
    refreshRoster();
    if (!creating_ && rosterTable_->rowCount() > 0) loadPlayerIntoForm(rosterTable_->currentRow() >= 0
                                                                             ? rosterTable_->currentRow() : 0);
    // 构造阶段数据还没载入，保存和新建按钮被关掉；载入完成后在这里重新启用。
    setBusy(context_.busy());
}

void EditorPage::setBusy(bool busy)
{
    const bool ready = context_.hasData() && !busy;
    saveButton_->setEnabled(ready);
    newButton_->setEnabled(ready);
    resetButton_->setEnabled(ready);
    cancelButton_->setEnabled(ready);
    teamCombo_->setEnabled(ready);
}

void EditorPage::populateTeams()
{
    const int previous = teamCombo_->currentData().isValid() ? teamCombo_->currentData().toInt() : 1;
    teamCombo_->blockSignals(true);
    teamCombo_->clear();
    if (context_.hasData())
    {
        for (const auto& [teamId, club] : context_.data().teams)
        {
            teamCombo_->addItem(QString::fromStdString(club.name), teamId);
        }
        const int index = teamCombo_->findData(previous);
        teamCombo_->setCurrentIndex(index >= 0 ? index : 0);
    }
    teamCombo_->blockSignals(false);
}

void EditorPage::refreshRoster()
{
    ui::clearTable(rosterTable_);
    if (!context_.hasData() || teamCombo_->currentIndex() < 0) return;
    const int teamId = teamCombo_->currentData().toInt();
    const auto found = context_.data().teams.find(teamId);
    if (found == context_.data().teams.end()) return;
    const team& club = found->second;

    rosterTable_->setRowCount(static_cast<int>(club.playerlist.size()));
    for (int row = 0; row < static_cast<int>(club.playerlist.size()); ++row)
    {
        const player& athlete = club.playerlist[static_cast<std::size_t>(row)];
        auto* nameItem = ui::textItem(QString::fromStdString(athlete.name));
        nameItem->setData(Qt::UserRole, athlete.id);
        rosterTable_->setItem(row, 0, ui::centerItem(ui::starterRole(static_cast<std::size_t>(row))));
        rosterTable_->setItem(row, 1, ui::centerItem(ui::positionShort(athlete.position)));
        rosterTable_->setItem(row, 2, nameItem);
        rosterTable_->setItem(row, 3, ui::numberItem(athlete.GetOverallRating()));
        rosterTable_->setItem(row, 4, ui::numberItem(athlete.height_cm));
        rosterTable_->setItem(row, 5, ui::numberItem(athlete.weight_kg));
    }
    ui::syncHeaderAlignment(rosterTable_);
}

// ==================== 表单 ====================
void EditorPage::setFormFromPlayer(const player& athlete)
{
    nameEdit_->setText(QString::fromStdString(athlete.name));
    positionCombo_->setCurrentIndex(static_cast<int>(athlete.position));
    heightSpin_->setValue(athlete.height_cm);
    weightSpin_->setValue(athlete.weight_kg);
    const auto& fields = ui::abilityFields();
    for (int i = 0; i < static_cast<int>(fields.size()); ++i)
    {
        const int value = athlete.*fields[static_cast<std::size_t>(i)].value;
        abilitySpins_[i]->setValue(value);
        abilitySliders_[i]->setValue(value);
    }
}

void EditorPage::loadPlayerIntoForm(int rosterRow)
{
    if (!context_.hasData() || rosterRow < 0 || rosterRow >= rosterTable_->rowCount()) return;
    const int teamId = teamCombo_->currentData().toInt();
    const auto found = context_.data().teams.find(teamId);
    if (found == context_.data().teams.end()) return;
    const team& club = found->second;
    if (rosterRow >= static_cast<int>(club.playerlist.size())) return;

    original_ = club.playerlist[static_cast<std::size_t>(rosterRow)];
    editingPlayerId_ = original_.id;
    creating_ = false;
    setFormFromPlayer(original_);
    modeLabel_->setText(QStringLiteral("编辑现有球员：%1（ID %2）")
                            .arg(QString::fromStdString(original_.name))
                            .arg(original_.id));
    saveButton_->setText(QStringLiteral("保存修改"));
    starterCheck_->setVisible(false);
    cancelButton_->setVisible(false);
    presetCheck_->setVisible(false);
    messageLabel_->clear();
    updatePreview();
}

void EditorPage::startNewPlayer()
{
    creating_ = true;
    editingPlayerId_ = 0;
    original_ = MakeCustomPlayerDraft(static_cast<PlayerPosition>(positionCombo_->currentData().toInt()));
    setFormFromPlayer(original_);
    nameEdit_->clear();
    nameEdit_->setFocus();
    modeLabel_->setText(QStringLiteral("新建球员"));
    saveButton_->setText(QStringLiteral("创建并加入球队"));
    starterCheck_->setVisible(true);
    cancelButton_->setVisible(true);
    presetCheck_->setVisible(true);
    messageLabel_->clear();
    updatePreview();
}

void EditorPage::applyPositionPreset()
{
    const player preset = MakeCustomPlayerDraft(static_cast<PlayerPosition>(positionCombo_->currentData().toInt()));
    heightSpin_->setValue(preset.height_cm);
    weightSpin_->setValue(preset.weight_kg);
    const auto& fields = ui::abilityFields();
    for (int i = 0; i < static_cast<int>(fields.size()); ++i)
    {
        const int value = preset.*fields[static_cast<std::size_t>(i)].value;
        abilitySpins_[i]->setValue(value);
        abilitySliders_[i]->setValue(value);
    }
}

player EditorPage::draftFromForm() const
{
    // 以原球员或位置预设为底，只覆盖表单可编辑的字段，其余档案保持不变。
    player draft = original_;
    draft.name = nameEdit_->text().toStdString();
    draft.position = static_cast<PlayerPosition>(positionCombo_->currentData().toInt());
    draft.height_cm = heightSpin_->value();
    draft.weight_kg = weightSpin_->value();
    const auto& fields = ui::abilityFields();
    for (int i = 0; i < static_cast<int>(fields.size()); ++i)
    {
        draft.*fields[static_cast<std::size_t>(i)].value = abilitySpins_[i]->value();
    }
    return draft;
}

void EditorPage::updatePreview()
{
    const player draft = draftFromForm();
    const int total = TotalEditableAbility(draft);
    if (creating_)
    {
        const int remaining = customPlayerAbilityBudget - total;
        budgetLabel_->setText(QStringLiteral("已分配 %1 / %2 点，剩余 %3 点")
                                  .arg(total)
                                  .arg(customPlayerAbilityBudget)
                                  .arg(remaining));
        budgetLabel_->setObjectName(remaining < 0 ? QStringLiteral("Warning") : QStringLiteral("Good"));
    }
    else
    {
        budgetLabel_->setText(QStringLiteral("已分配 %1 点。编辑现有球员不受 %2 点预算限制，单项须在 0–99 之间。")
                                  .arg(total)
                                  .arg(customPlayerAbilityBudget));
        budgetLabel_->setObjectName(QStringLiteral("Muted"));
    }
    budgetLabel_->style()->unpolish(budgetLabel_);
    budgetLabel_->style()->polish(budgetLabel_);

    previewLabel_->setText(QStringLiteral("综合评分 %1 ｜ 基础命中率：近篮 %2%，中投 %3%，三分 %4%，罚球 %5%")
                               .arg(draft.GetOverallRating())
                               .arg(draft.GetCloseShotChance())
                               .arg(draft.GetMidRangeChance())
                               .arg(draft.GetThreePointChance())
                               .arg(draft.GetFreeThrowChance()));
}

void EditorPage::resetForm()
{
    if (creating_)
    {
        const auto position = static_cast<PlayerPosition>(positionCombo_->currentData().toInt());
        original_ = MakeCustomPlayerDraft(position);
        setFormFromPlayer(original_);
        nameEdit_->clear();
    }
    else
    {
        setFormFromPlayer(original_);
    }
    messageLabel_->clear();
    updatePreview();
}

// ==================== 保存 ====================
void EditorPage::save()
{
    if (!context_.hasData() || context_.busy()) return;
    if (teamCombo_->currentIndex() < 0) return;
    const int teamId = teamCombo_->currentData().toInt();
    const player draft = draftFromForm();

    // 统一的提示方式：按成功或失败切换文字颜色。
    const auto showMessage = [this](bool good, const QString& text) {
        messageLabel_->setObjectName(good ? QStringLiteral("Good") : QStringLiteral("Warning"));
        messageLabel_->setText(text);
        messageLabel_->style()->unpolish(messageLabel_);
        messageLabel_->style()->polish(messageLabel_);
    };

    if (!creating_ && editingPlayerId_ == 0)
    {
        showMessage(false, QStringLiteral("请先在名单中选择要编辑的球员。"));
        return;
    }

    try
    {
        int savedId = 0;
        if (creating_)
        {
            savedId = nba::AddCustomPlayer(context_.data(), teamId, draft, starterCheck_->isChecked());
        }
        else
        {
            savedId = nba::EditRosterPlayer(context_.data(), teamId, editingPlayerId_, draft);
        }

        const QString successText = creating_
                                        ? QStringLiteral("已创建球员并加入 %1（ID %2）。").arg(teamCombo_->currentText()).arg(savedId)
                                        : QStringLiteral("已保存 %1 的修改。").arg(QString::fromStdString(draft.name));
        creating_ = false;
        // 保存成功后通知其他页面刷新阵容和球队下拉框。
        context_.notifyDataEdited();
        refreshRoster();
        // 重新载入保存后的球员，表单与名单保持一致。
        for (int row = 0; row < rosterTable_->rowCount(); ++row)
        {
            if (rosterTable_->item(row, 2) && rosterTable_->item(row, 2)->data(Qt::UserRole).toInt() == savedId)
            {
                rosterTable_->selectRow(row);
                loadPlayerIntoForm(row);
                break;
            }
        }
        showMessage(true, successText);
    }
    catch (const std::exception& error)
    {
        // 引擎的校验信息直接展示，例如姓名不能为空、单项越界或新建超出 640 点。
        showMessage(false, QStringLiteral("保存失败：%1").arg(QString::fromUtf8(error.what())));
    }
}
