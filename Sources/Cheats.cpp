#include "Cheats.hpp"

#include <cstring>

#include "Caves.hpp"
#include "Game.hpp"
#include "Patch.hpp"

namespace SW {
using namespace CTRPluginFramework;

// ---------------------------------------------------------------------------
// 共通
// ---------------------------------------------------------------------------
void SetEntrySuffix(MenuEntry *entry, const std::string &suffix) {
    auto *base = reinterpret_cast<std::string *>(entry->GetArg());
    if (base == nullptr) {
        base = new std::string(entry->Name());
        entry->SetArg(base);
    }
    entry->Name() = suffix.empty() ? *base : (*base + " (" + suffix + ")");
}

static u32 FloatBits(float f) {
    u32 u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

static void AddFloat(u32 address, float delta) {
    float v;
    if (Process::ReadFloat(address, v))
        Process::WriteFloat(address, v + delta);
}

// ON の間はパッチを当て、OFF で戻す（パッチは複数コードで共有）
static void PatchToggle(MenuEntry *entry, PatchSet &set, bool &state) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        if (!state) {
            set.Acquire();
            state = true;
        }
    } else if (state) {
        set.Release();
        state = false;
    }
}

// ケーブ＋フラグの組み合わせ
static void FlagToggle(MenuEntry *entry, PatchSet &set, bool &state, u32 flag) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        PatchToggle(entry, set, state);
        Process::Write8(flag, 1);
    } else {
        Process::Write8(flag, 0);
        PatchToggle(entry, set, state);
    }
}

// 一度だけ実行してエントリを切る
static bool RunOnce(MenuEntry *entry) {
    if (!entry->IsActivated())
        return false;
    entry->Disable();
    return IsSupportedBuild();
}

// ---------------------------------------------------------------------------
// ケーブとフック
// ---------------------------------------------------------------------------
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

// ダメージ処理 0x499B20 → ケーブ（無敵 / 一撃 / 吸収 / 死なない）
static CodePatch sDmgCave(kDmgCaveAddr, kDmgCave, COUNT_OF(kDmgCave));
static CodePatch sDmgHook(0x00499B20, {MakeBL(0x00499B20, kDmgCaveAddr)});
static PatchSet  sDmgSet{&sDmgCave, &sDmgHook};

// 会心判定 0x48DFA8〜0x48DFC0 → ケーブ
static CodePatch sCritCave(kCritCaveAddr, kCritCave, COUNT_OF(kCritCave));
static CodePatch sCritNop1(0x0048DFB0, {0xE320F000});
static CodePatch sCritHook(0x0048DFBC, {MakeBL(0x0048DFBC, kCritCaveAddr)});
static CodePatch sCritNop2(0x0048DFC0, {0xE320F000});
static PatchSet  sCritSet{&sCritCave, &sCritNop1, &sCritHook, &sCritNop2};

// 無反動: 移動コンポーネントの動作スロット処理 0x62F294 で自分のスロットの状態を2に固定する。
// 技の段階処理 0x4E2384 も監視し、自分の技が段階3/4になったら一時停止（攻撃の開始処理とエフェクトを残す）
static CodePatch sSlotCave(kSlotCaveAddr, kSlotCave, COUNT_OF(kSlotCave));
static CodePatch sSlotHook(0x0062F294, {MakeBL(0x0062F294, kSlotCaveAddr)});
static CodePatch sStageCave(kStageCaveAddr, kStageCave, COUNT_OF(kStageCave));
static CodePatch sStageHook(0x004E2384, {MakeBL(0x004E2384, kStageCaveAddr)});
static PatchSet  sNoRecoilSet{&sSlotCave, &sSlotHook, &sStageCave, &sStageHook};

// 攻撃判定タイマーの登録 (BL 0x3D7988) 3か所 → ケーブ（自分の技なら登録せず即コールバック）
static CodePatch sSkipCave(kSkipCaveAddr, kSkipCave, COUNT_OF(kSkipCave));
static CodePatch sSkipHook1(0x00491400, {MakeBL(0x00491400, kSkipCaveAddr)});
static CodePatch sSkipHook2(0x004B5C60, {MakeBL(0x004B5C60, kSkipCaveAddr)});
static CodePatch sSkipHook3(0x004BD494, {MakeBL(0x004BD494, kSkipCaveAddr)});
static PatchSet  sSkipSet{&sSkipCave, &sSkipHook1, &sSkipHook2, &sSkipHook3};

// ---------------------------------------------------------------------------
// 移動・映像
// ---------------------------------------------------------------------------
static float sMoveStep = 12.0f;

void CoordinateMove(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;

    // Hotkeys[0] = 水平移動の修飾キー、[1] = 上昇、[2] = 下降
    if (entry->Hotkeys[0].IsDown()) {
        if (Controller::IsKeyDown(Key::DPadRight)) AddFloat(Addr::PosX, sMoveStep);
        if (Controller::IsKeyDown(Key::DPadLeft))  AddFloat(Addr::PosX, -sMoveStep);
        if (Controller::IsKeyDown(Key::DPadUp))    AddFloat(Addr::PosZ, -sMoveStep);
        if (Controller::IsKeyDown(Key::DPadDown))  AddFloat(Addr::PosZ, sMoveStep);
    }
    if (entry->Hotkeys[1].IsDown()) AddFloat(Addr::PosY, sMoveStep * (11.0f / 12.0f));
    if (entry->Hotkeys[2].IsDown()) AddFloat(Addr::PosY, -sMoveStep * (11.0f / 12.0f));
}

void CoordinateMoveMenu(MenuEntry *entry) {
    float v = sMoveStep;
    if (Keyboard("1フレームに動く距離（通常 12.0）").Open(v, sMoveStep) >= 0 && v > 0.0f) {
        sMoveStep = v;
        SetEntrySuffix(entry, Utils::Format("%.1f", sMoveStep));
    }
}

void MoonJump(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    if (!entry->Hotkeys[0].IsDown())
        return;

    u32 app = GetApp(), fps = 0;
    float step = 0.7627f; // 30FPS
    if (app && Process::Read32(app + 0x624, fps) && fps == 0x101)
        step = 0.3828f;   // 60FPS
    Process::Write32(Addr::FallState, Addr::FallSlow);
    AddFloat(Addr::PosY, step);
}

void SlowFall(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(Addr::FallState, Addr::FallSlow);
}

static CodePatch sWall(0x002B5CA0, {0xE24D301C, 0xE3A09001});
static PatchSet  sWallSet{&sWall};
static bool      sWallOn = false;
void WallThrough(MenuEntry *entry) { PatchToggle(entry, sWallSet, sWallOn); }

static CodePatch sCamera(0x00123A54, {0xEA000071});
static PatchSet  sCameraSet{&sCamera};
static bool      sCameraOn = false;
void CameraSwitch(MenuEntry *entry) { PatchToggle(entry, sCameraSet, sCameraOn); }

// 移動速度の定数 0x636354 (元 1.0)
static float      sMoveSpeed = 2.0f;
static CodePatch *sMoveSpeedPatch = nullptr;
void MoveSpeed(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        if (sMoveSpeedPatch == nullptr) {
            sMoveSpeedPatch = new CodePatch(0x00636354, {FloatBits(sMoveSpeed)});
            sMoveSpeedPatch->Apply();
        }
    } else if (sMoveSpeedPatch) {
        sMoveSpeedPatch->Restore();
        delete sMoveSpeedPatch;
        sMoveSpeedPatch = nullptr;
    }
}

void MoveSpeedMenu(MenuEntry *entry) {
    float v = sMoveSpeed;
    if (Keyboard("移動速度の倍率（通常 1.0）").Open(v, sMoveSpeed) < 0 || v <= 0.0f)
        return;
    sMoveSpeed = v;
    SetEntrySuffix(entry, Utils::Format("×%.1f", sMoveSpeed));
    if (sMoveSpeedPatch) { // 実行中なら当て直す
        sMoveSpeedPatch->Restore();
        delete sMoveSpeedPatch;
        sMoveSpeedPatch = new CodePatch(0x00636354, {FloatBits(sMoveSpeed)});
        sMoveSpeedPatch->Apply();
    }
}

// ゲームスピード app+0xA68
static float sGameSpeed = 2.0f;
void GameSpeed(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    u32 app = GetApp();
    if (app == 0)
        return;
    Process::WriteFloat(app + 0xA68, entry->IsActivated() ? sGameSpeed : 1.0f);
}

void GameSpeedMenu(MenuEntry *entry) {
    static const float kValues[] = {1.0f, 2.0f, 3.0f, 5.0f, 10.0f};
    int r = Keyboard("ゲームスピード", {"×1.0", "×2.0", "×3.0", "×5.0", "×10.0"}).Open();
    if (r < 0)
        return;
    sGameSpeed = kValues[r];
    SetEntrySuffix(entry, Utils::Format("×%.1f", sGameSpeed));
}

// FPS app+0x624 (0x401 = 15 / 0x201 = 30 / 0x101 = 60)
static u32 sFps = 0x101;
void FpsChange(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    u32 app = GetApp();
    if (app == 0)
        return;
    Process::Write32(app + 0x624, entry->IsActivated() ? sFps : 0x201);
}

void FpsChangeMenu(MenuEntry *entry) {
    static const u32 kValues[] = {0x401, 0x201, 0x101};
    static const char *kNames[] = {"15FPS", "30FPS", "60FPS"};
    int r = Keyboard("FPS", {"15FPS", "30FPS (通常)", "60FPS"}).Open();
    if (r < 0)
        return;
    sFps = kValues[r];
    SetEntrySuffix(entry, kNames[r]);
}

// ---------------------------------------------------------------------------
// バトル
// ---------------------------------------------------------------------------
static bool sInvincibleOn = false, sNoDeathOn = false, sOneHitOn = false, sDrainOn = false;
void Invincible(MenuEntry *entry) { FlagToggle(entry, sDmgSet, sInvincibleOn, Addr::FlagInvincible); }
void NoDeath(MenuEntry *entry)    { FlagToggle(entry, sDmgSet, sNoDeathOn, Addr::FlagNoDeath); }
void OneHit(MenuEntry *entry)     { FlagToggle(entry, sDmgSet, sOneHitOn, Addr::FlagOneHit); }
void HpDrain(MenuEntry *entry)    { FlagToggle(entry, sDmgSet, sDrainOn, Addr::FlagDrain); }

void InfiniteHp(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 chara = GetPlayerChara(), maxHp = 0;
    if (chara && Process::Read32(chara + 0x4C, maxHp))
        Process::Write32(chara + 0x196C, maxHp);
}

void SelfDestruct(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    u32 chara = GetPlayerChara();
    if (chara)
        Process::Write32(chara + 0x196C, 0);
}

static bool sNoRecoilOn = false;
static int  sNoRecoilPause = 0;
static constexpr u32 kSkillEvent = 0x008B8F0C; // 技の段階3/4（ケーブが立てる）
static constexpr u32 kPause      = 0x008B8F0D; // 無反動の一時停止
static constexpr int kPauseFrames = 60;         // 技の開始から約2秒（30FPS）
void NoRecoil(MenuEntry *entry) {
    FlagToggle(entry, sNoRecoilSet, sNoRecoilOn, Addr::FlagNoRecoil);
    if (!IsSupportedBuild())
        return;
    if (!entry->IsActivated()) {
        sNoRecoilPause = 0;
        Process::Write8(kSkillEvent, 0);
        Process::Write8(kPause, 0);
        return;
    }
    u8 ev = 0;
    if (Process::Read8(kSkillEvent, ev) && ev) {
        Process::Write8(kSkillEvent, 0);
        sNoRecoilPause = kPauseFrames;
    } else if (sNoRecoilPause > 0 && --sNoRecoilPause == 0) {
        Process::Write8(kPause, 0);
    }
}

// 調査用: 自分のスロットで動作が始まるたびに通知する（無反動 ON のときだけ記録される）
void NoRecoilProbe(MenuEntry *entry) {
    static u32 last = 0;
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 count = 0, slot = 0, type = 0, a = 0, b = 0;
    if (!Process::Read32(0x008B8F40, count) || count == last)
        return;
    last = count;
    Process::Read32(0x008B8F44, slot);
    Process::Read32(0x008B8F48, type);
    Process::Read32(0x008B8F4C, a);
    Process::Read32(0x008B8F50, b);
    OSD::Notify(Utils::Format("開始 枠%lu 種類%02lX(%lX) %08lX %08lX", slot, type & 0xFF, type & 0xF, a, b));
}

// 即技発動: 攻撃判定を即出す + 技モーションを記録+0x918 の速度で一瞬で再生
static float sSkillSpeed = 100.0f;
static bool  sInstantOn = false;
void InstantSkill(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    FlagToggle(entry, sSkipSet, sInstantOn, Addr::FlagInstant);
    u32 rec = GetPlayerRecord();
    if (rec)
        Process::WriteFloat(rec + 0x918, entry->IsActivated() ? sSkillSpeed : 1.0f);
}

void InstantSkillMenu(MenuEntry *entry) {
    float v = sSkillSpeed;
    if (Keyboard("技モーションの再生速度（標準 100.0）").Open(v, sSkillSpeed) >= 0 && v > 0.0f) {
        sSkillSpeed = v;
        SetEntrySuffix(entry, Utils::Format("×%.0f", sSkillSpeed));
    }
}

static CodePatch sCooldown1(0x004D00DC, {0xE3A00001});
static CodePatch sCooldown2(0x004D1014, {0xE3A00001});
static PatchSet  sCooldownSet{&sCooldown1, &sCooldown2};
static bool      sCooldownOn = false;
void NoCooldown(MenuEntry *entry) { PatchToggle(entry, sCooldownSet, sCooldownOn); }

void MaxJp(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 base = 0;
    if (Process::Read32(Addr::BattleStatus, base) && base)
        Process::WriteFloat(base + 0x33F8, 123.0f);
}

void NoCharge(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 chara = GetPlayerChara();
    if (chara)
        Process::Write8(chara + 0x1C4, 2);
}

void MaxJaraBreak(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 chara = GetPlayerChara();
    u16 max = 0;
    if (chara && Process::Read16(chara + 0x52, max))
        Process::Write16(chara + 0x1970, max);
}

static CodePatch sSnackCost(0x0049466C, {0xE1A00000});
static PatchSet  sSnackCostSet{&sSnackCost};
static bool      sSnackCostOn = false;
void NoSnackGaugeCost(MenuEntry *entry) { PatchToggle(entry, sSnackCostSet, sSnackCostOn); }

static bool sCritOn = false;
void AlwaysCritical(MenuEntry *entry) { FlagToggle(entry, sCritSet, sCritOn, Addr::FlagCritical); }

void AlwaysEvade(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 base = 0;
    if (Process::Read32(0x0082FB4C, base) && base)
        Process::Write32(base + 0x2F60, 0x00260001);
}

static void RefillU16(u32 maxOffset) {
    u32 base = 0;
    u16 max = 0;
    if (Process::Read32(Addr::BattleStatus, base) && base && Process::Read16(base + maxOffset, max))
        Process::Write16(base + maxOffset + 2, max);
}

void InfiniteColon(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        RefillU16(0x2950);
}

void InfiniteDrink(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        RefillU16(0x295C);
}

static void EndMission(bool clear) {
    u32 mgr = GetBattleManager(), flags = 0;
    if (mgr == 0 || !Process::Read32(mgr + 0x28, flags))
        return;
    flags = clear ? (flags | 0x40) : (flags & ~0x40u);
    Process::Write32(mgr + 0x28, flags);
    Process::Write8(mgr + 0x150, 2);
}

void MissionClear(MenuEntry *entry) { if (RunOnce(entry)) EndMission(true); }
void MissionFail(MenuEntry *entry)  { if (RunOnce(entry)) EndMission(false); }

// ---------------------------------------------------------------------------
// プレイヤー
// ---------------------------------------------------------------------------
static u32 sMoney = 99999999;
void SetMoney(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(Addr::Money, sMoney);
}

void SetMoneyMenu(MenuEntry *entry) {
    u32 v = sMoney;
    Keyboard kb("ギラン（0〜99999999）");
    kb.IsHexadecimal(false);
    if (kb.Open(v, sMoney) >= 0) {
        sMoney = v > 99999999 ? 99999999 : v;
        SetEntrySuffix(entry, std::to_string(sMoney));
    }
}

static u32 AskCount(MenuEntry *entry, u32 current) {
    static const u32 kValues[] = {1, 99, 255, 999};
    int r = Keyboard("個数", {"1個", "99個", "255個", "999個"}).Open();
    if (r < 0)
        return current;
    SetEntrySuffix(entry, std::to_string(kValues[r]) + "個");
    return kValues[r];
}

static u32 sItemCount = 999, sMaterialCount = 999;
void ItemCount(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    for (u32 i = 0; i < 0x4D; i++)
        Process::Write32(Addr::Items + i * 0x10, sItemCount);
}
void ItemCountMenu(MenuEntry *entry) { sItemCount = AskCount(entry, sItemCount); }

void MaterialCount(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    for (u32 i = 0; i < 0xDF; i++)
        Process::Write16(Addr::Materials + i * 0x10, static_cast<u16>(sMaterialCount));
}
void MaterialCountMenu(MenuEntry *entry) { sMaterialCount = AskCount(entry, sMaterialCount); }

static CodePatch sItemConsume(0x005151E4, {0xE1A01001});
static PatchSet  sItemConsumeSet{&sItemConsume};
static bool      sItemConsumeOn = false;
void NoItemConsume(MenuEntry *entry) { PatchToggle(entry, sItemConsumeSet, sItemConsumeOn); }

void SnackStatusMax(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    for (u32 i = 0; i < 0x12B; i++) {
        u32 base = Addr::Snacks + i * 0x60;
        for (u32 off = 0; off <= 0x10; off += 4)
            Process::Write32(base + off, 0x0000FFFF);
    }
}

void AllMissionsClear(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    for (u32 i = 0; i < 4; i++)
        Process::Write32(Addr::Missions + i * 4, 0xFFFFFFFF);
}

void StorySkip(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    for (u32 i = 0; i < 3; i++)
        Process::Write32(Addr::Story + i * 4, 0xFFFFFFFF);
}

// フェアリポンを開いたときの遷移先 0x3F8FE0 (元 0x7E4)
static u32        sScreenId = 0xA9B;
static CodePatch *sScreenPatch = nullptr;
void FairyponJump(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        if (sScreenPatch == nullptr) {
            sScreenPatch = new CodePatch(0x003F8FE0, {sScreenId});
            sScreenPatch->Apply();
        }
    } else if (sScreenPatch) {
        sScreenPatch->Restore();
        delete sScreenPatch;
        sScreenPatch = nullptr;
    }
}

void FairyponJumpMenu(MenuEntry *entry) {
    static const u32 kIds[] = {0xA9B, 0x834, 0x7FE, 0x86A};
    static const char *kNames[] = {"お宝報酬画面", "ジャラタッチ", "ジャラ変更", "自販機"};
    int r = Keyboard("フェアリポンを開いたときの遷移先", {"お宝報酬画面", "ジャラタッチ", "ジャラ変更", "自販機（購入不可）"}).Open();
    if (r < 0)
        return;
    sScreenId = kIds[r];
    SetEntrySuffix(entry, kNames[r]);
    if (sScreenPatch) {
        sScreenPatch->Restore();
        delete sScreenPatch;
        sScreenPatch = new CodePatch(0x003F8FE0, {sScreenId});
        sScreenPatch->Apply();
    }
}
} // namespace SW
