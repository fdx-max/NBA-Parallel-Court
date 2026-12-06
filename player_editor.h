#pragma once
#include "team.h"
#include <map>

// ==================== 新建球员与档案同步 ====================
inline constexpr int customPlayerAbilityBudget = 640;

// 把位置枚举转换成界面可读的中文名称和英文缩写。
std::string PlayerPositionName(PlayerPosition position);
// 取得所选位置的预设身高、体重和八项能力，用于初始化新建表单。
player MakeCustomPlayerDraft(PlayerPosition position);
// 计算八项能力的总点数，控制台与前端可共用同一套预算计算。
int TotalEditableAbility(const player& playerValue);
// 把历史档案映射到可编辑字段，身体条件等缺失数据使用位置预设。
void PreparePlayerForEditor(player& playerValue, int rosterSlot);
// 保存有效的属性修改后，把编辑器数值同步到比赛用的投篮和回合档案。
void UpdateGameProfile(player& playerValue, const player& before, bool creatingNewPlayer);
// 按球员位置和首发或替补角色入队，维护对应位置的轮换顺序。
void InsertPlayerIntoTeam(team& teamValue, const player& playerValue, bool starter);
// ==================== 控制台编辑入口 ====================
// 只允许修改 playableTeamIds 中的球队，修改结果写回调用方的目录和阵容。
void RunPlayerCustomization(std::map<int, player>& playerCatalog,
                            std::map<int, team>& teamCatalog,
                            const std::vector<int>& playableTeamIds);
