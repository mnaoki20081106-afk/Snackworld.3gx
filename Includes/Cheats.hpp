#pragma once

#include <CTRPluginFramework.hpp>
#include <initializer_list>
#include <string>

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

// ステータス強化
void FastRecovery(MenuEntry *entry);
void FastAttack(MenuEntry *entry);
void HighCritRate(MenuEntry *entry);
void HighCritPower(MenuEntry *entry);
void HighShootChance(MenuEntry *entry);
void HighDropRate(MenuEntry *entry);
void FastExp(MenuEntry *entry);
void FastSnackBar(MenuEntry *entry);
void AllEnemiesAggro(MenuEntry *entry);
void MaxCarbonara(MenuEntry *entry);
void AutoRapid(MenuEntry *entry);

// 選択肢グループ（同じグループでは1つだけ ON）
MenuEntry *MakeGameSpeedEntry(const std::string &name, float v, const std::string &note = "");
MenuEntry *MakeFpsEntry(const std::string &name, u32 v);
MenuEntry *MakeMoneyEntry(const std::string &name, u32 v);
MenuEntry *MakeItemCountEntry(const std::string &name, u32 v);
MenuEntry *MakeMaterialCountEntry(const std::string &name, u32 v);
MenuEntry *MakeFairyponEntry(const std::string &name, u32 v);
// まだ作っていないコード
MenuEntry *MakePlaceholder(const std::string &name, const std::string &note = "");
void SnackCallMax(MenuEntry *entry);
void BossKill(MenuEntry *entry);

// ROM パッチのエントリを作る（ON で当てて OFF で戻す）
MenuEntry *MakePatchEntry(const std::string &name, u32 address, std::initializer_list<u32> words,
                          const std::string &note = "");

// FD 型のコード（中身をケーブに置き、site の命令を BL でケーブへ飛ばす）のエントリを作る
MenuEntry *MakeHookEntry(const std::string &name, u32 site, std::initializer_list<u32> body,
                         const std::string &note = "");

// 理想の構成から追加
void Rotate(MenuEntry *entry);
void AirWalk(MenuEntry *entry);
void BlackTopScreen(MenuEntry *entry);
void BlackBottomScreen(MenuEntry *entry);
void WorldGlitch(MenuEntry *entry);
void BossMove(MenuEntry *entry);
void NoDamageTaken(MenuEntry *entry);
void MaxGreatPoint(MenuEntry *entry);
void MaxFriendship(MenuEntry *entry);
void RegisterItemEntries(MenuEntry *noConsume, MenuEntry *use999);

// 共通: エントリ名の末尾に今の設定を表示する
void SetEntrySuffix(MenuEntry *entry, const std::string &suffix);
} // namespace SW
