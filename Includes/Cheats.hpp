#pragma once

#include <CTRPluginFramework.hpp>

namespace SW {
using CTRPluginFramework::MenuEntry;

// 移動・映像
void CoordinateMove(MenuEntry *entry);
void CoordinateMoveMenu(MenuEntry *entry);
void MoonJump(MenuEntry *entry);
void SlowFall(MenuEntry *entry);
void WallThrough(MenuEntry *entry);
void MoveSpeed(MenuEntry *entry);
void MoveSpeedMenu(MenuEntry *entry);
void GameSpeed(MenuEntry *entry);
void GameSpeedMenu(MenuEntry *entry);
void FpsChange(MenuEntry *entry);
void FpsChangeMenu(MenuEntry *entry);
void CameraSwitch(MenuEntry *entry);

// バトル
void Invincible(MenuEntry *entry);
void NoDeath(MenuEntry *entry);
void OneHit(MenuEntry *entry);
void HpDrain(MenuEntry *entry);
void InfiniteHp(MenuEntry *entry);
void SelfDestruct(MenuEntry *entry);
void NoRecoil(MenuEntry *entry);
void NoRecoilProbe(MenuEntry *entry);
void InstantSkill(MenuEntry *entry);
void InstantSkillMenu(MenuEntry *entry);
void NoCooldown(MenuEntry *entry);
void MaxJp(MenuEntry *entry);
void NoCharge(MenuEntry *entry);
void MaxJaraBreak(MenuEntry *entry);
void NoSnackGaugeCost(MenuEntry *entry);
void AlwaysCritical(MenuEntry *entry);
void AlwaysEvade(MenuEntry *entry);
void InfiniteColon(MenuEntry *entry);
void InfiniteDrink(MenuEntry *entry);
void MissionClear(MenuEntry *entry);
void MissionFail(MenuEntry *entry);

// プレイヤー
void SetMoney(MenuEntry *entry);
void SetMoneyMenu(MenuEntry *entry);
void ItemCount(MenuEntry *entry);
void ItemCountMenu(MenuEntry *entry);
void MaterialCount(MenuEntry *entry);
void MaterialCountMenu(MenuEntry *entry);
void NoItemConsume(MenuEntry *entry);
void SnackStatusMax(MenuEntry *entry);
void AllMissionsClear(MenuEntry *entry);
void StorySkip(MenuEntry *entry);
void FairyponJump(MenuEntry *entry);
void FairyponJumpMenu(MenuEntry *entry);

// 共通: エントリ名の末尾に今の設定を表示する
void SetEntrySuffix(MenuEntry *entry, const std::string &suffix);
} // namespace SW
