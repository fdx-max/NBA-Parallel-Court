#pragma once

#include "app_context.h"
#include "ui_common.h"

#include <QList>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;

// 球员编辑：修改现有球员或创建新球员，新建的八项能力预算上限为 640 点。
class EditorPage : public QWidget
{
    Q_OBJECT

public:
    explicit EditorPage(AppContext& context, QWidget* parent = nullptr);

    void reloadFromData();
    void setBusy(bool busy);

private:
    QWidget* buildRosterCard();
    QWidget* buildFormCard();

    void populateTeams();
    void refreshRoster();
    void loadPlayerIntoForm(int rosterRow);
    void startNewPlayer();
    void applyPositionPreset();
    void updatePreview();
    void save();
    void resetForm();
    player draftFromForm() const;
    void setFormFromPlayer(const player& athlete);

    AppContext& context_;
    QComboBox* teamCombo_ = nullptr;
    QTableWidget* rosterTable_ = nullptr;
    QPushButton* newButton_ = nullptr;

    QLabel* modeLabel_ = nullptr;
    QLineEdit* nameEdit_ = nullptr;
    QComboBox* positionCombo_ = nullptr;
    QCheckBox* presetCheck_ = nullptr;
    QSpinBox* heightSpin_ = nullptr;
    QSpinBox* weightSpin_ = nullptr;
    QList<QSlider*> abilitySliders_;
    QList<QSpinBox*> abilitySpins_;
    QLabel* budgetLabel_ = nullptr;
    QLabel* previewLabel_ = nullptr;
    QLabel* messageLabel_ = nullptr;
    QCheckBox* starterCheck_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* resetButton_ = nullptr;
    QPushButton* cancelButton_ = nullptr;

    bool creating_ = false;
    int editingPlayerId_ = 0;
    player original_{};
};
