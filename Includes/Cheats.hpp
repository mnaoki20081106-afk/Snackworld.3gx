#pragma once

#include <CTRPluginFramework.hpp>
#include <initializer_list>
#include <string>

namespace SW {
using CTRPluginFramework::MenuEntry;

// 移動・映像
void CoordinateMove(MenuEntry *entry);
void TouchWarp(MenuEntry *entry);
void CoordinateMoveMenu(MenuEntry *entry);
void MoonJump(MenuEntry *entry);
void SlowFall(MenuEntry *entry);
void WallThrough(MenuEntry *entry);
void EntityThrough(MenuEntry *entry);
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
void NoCharge(MenuEntry *entry);
void FlyingSlash(MenuEntry *entry);
void MalevolentShrine(MenuEntry *entry);
void RevealMap(MenuEntry *entry);
void RevealChests(MenuEntry *entry);
void RevealTraps(MenuEntry *entry);
void EnemyCarry(MenuEntry *entry);
void EnemyCarryMenu(MenuEntry *entry);
void DodgeChest(MenuEntry *entry);
void DodgeChestMenu(MenuEntry *entry);
void DodgeItem(MenuEntry *entry);
void MaxJaraBreak(MenuEntry *entry);
void ShutterChanceSure(MenuEntry *entry);
void ShutterChanceBoss(MenuEntry *entry);
void ShutterChanceInstant(MenuEntry *entry);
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
void SnackStatusMenu(MenuEntry *entry);
void BossScaleFix(MenuEntry *entry);
bool RunOnce(MenuEntry *entry);   // 一度だけ実行する項目。押された時に true
void AllMissionsClear(MenuEntry *entry);
void StorySkipMenu(MenuEntry *entry);   // 画面（StoryMenu.cpp）
const char *StoryNotReady(void);        // Mission.cpp。nullptr = 始められる
int StoryVariant(u32 id);
void StoryRaiseLimits(void);
u32 StoryGiveAll(void);
void StoryStart(void);
enum class GiveKind { Item, Snack, Jara, Fashion };
struct GiveResult { bool ok = false; u32 total = 0, made = 0, failed = 0; };
bool BagReady(void);                    // Items.cpp
GiveResult GiveAll(GiveKind kind, u32 value);   // 持っていない物を全部。value = 個数 / きずな（ハート半分 = 1）/ レベル
void StorySkipTick(void);  // 毎フレーム（メニューのコールバック）
bool StoryGiveItem(u32 id);     // ストーリースキップ用（Items.cpp）。持っていなければ渡す。ゲームのスレッドで
bool StoryGiveSnack(u32 id, u32 variant);
void FairyponJump(MenuEntry *entry);
void FairyponJumpMenu(MenuEntry *entry);

// 能力値
void HighCritRate(MenuEntry *entry);
void HighCritPower(MenuEntry *entry);
void FastSnackBar(MenuEntry *entry);
void AllEnemiesAggro(MenuEntry *entry);
void SpawnListMenu(MenuEntry *entry);   // 出現モンスター変更（Spawn.cpp）
std::vector<u32> CurrentSpawns();       // 今いるダンジョンの出現表の敵
void TownDungeon(MenuEntry *entry);     // 街ダンジョン化（Town.cpp）
void TownDungeonTick(void);             // 毎フレーム（メニューのコールバック）
bool TownFieldStep(u32 args);           // ゲームのスレッド。Mission.cpp の FieldButton から
bool InstallFieldHook(void);            // Mission.cpp
void MaxCarbonara(MenuEntry *entry);
void AutoRapid(MenuEntry *entry);

// 選択肢グループ（同じグループでは1つだけ ON）
// 選択肢は 1 エントリ + 歯車で値を選ぶ
MenuEntry *MakeGameSpeedEntry();
MenuEntry *MakeFpsEntry();
MenuEntry *MakeMoneyEntry();
MenuEntry *MakeItemCountEntry();
MenuEntry *MakeMaterialCountEntry();
MenuEntry *MakeFairyponEntry();
// まだ作っていないコード
MenuEntry *MakePlaceholder(const std::string &name, const std::string &note = "");
bool InstallShrine(void);   // ダメージの素通し（0x4B64DC）を含む。一度入れたら外さない
void BossKill(MenuEntry *entry);
void BossKillTick(void);   // 毎フレーム（メニューのコールバック）

// ROM パッチのエントリを作る（ON で当てて OFF で戻す）
void BossAlly(MenuEntry *entry); // 味方にしたボスが技で戦う
void BossKeep(MenuEntry *entry);
void BossKeepInit(MenuEntry *entry);
bool EnsureBossKeep(); // ボス技・ボススナック保存を ON にする。ON なら true
// フック用ケーブ（0x792600〜）を順に割り当てる
u32 AllocHookCave(u32 bytes);
// アイテムフォルダ（全部MAX / ギラン / アイテム / 素材 / CP）
void AddItemEntries(CTRPluginFramework::MenuFolder *folder);
MenuEntry *CreateGetJaraEntry();   // ジャラ入手（⚙️）
MenuEntry *CreateGetSnackEntry();  // スナック入手（⚙️）
MenuEntry *CreateGetAllJaraEntry();   // 全ジャラ入手（⚙️）
MenuEntry *CreateGetAllSnackEntry();  // 全スナック入手（⚙️）
MenuEntry *CreateGetFashionEntry();     // 指定服入手（⚙️）
MenuEntry *CreateGetAllFashionEntry();  // 全装備入手（⚙️）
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
std::string Cyan(const std::string &t);   // 名前の中の設定値を水色にする
void AddTreasureSlotEntries(CTRPluginFramework::MenuFolder *folder);   // Treasure.cpp: お宝ハックの報酬スロット 1〜4
} // namespace SW
