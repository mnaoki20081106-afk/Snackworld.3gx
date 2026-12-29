#include "Cheats.hpp"
#include "MenuStyle.hpp"

#include <cstring>
#include <unordered_map>

#include "Caves.hpp"
#include "Game.hpp"
#include "Patch.hpp"

namespace SW {
using namespace CTRPluginFramework;

// ---------------------------------------------------------------------------
// 共通
// ---------------------------------------------------------------------------
// 元の名前（値を付ける前）はエントリごとにここで持つ。Arg は SelectArg / ValueArg / SiteMode などが自分のデータに
// 使っているので、ここで Arg を std::string として読むと別の構造体を文字列扱いして巨大なコピー → new 失敗 → 起動時 abort になる
// （v1.0.46〜51 の起動直後の赤画面の原因）
static std::unordered_map<MenuEntry *, std::string> &BaseNames() {
    static std::unordered_map<MenuEntry *, std::string> names;
    return names;
}

void SetEntrySuffix(MenuEntry *entry, const std::string &suffix) {
    auto &names = BaseNames();
    auto it = names.find(entry);
    if (it == names.end())
        it = names.emplace(entry, entry->Name()).first;
    entry->Name() = suffix.empty() ? it->second : (it->second + " (" + suffix + ")");
}

// 水色で書いて、0x18（CTRPF の色を元に戻す）で閉じる。後ろの ")" は通常の色になる
std::string Cyan(const std::string &t) { return (Color(0x66, 0xD9, 0xFF) << t) + "\x18"; }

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

// 入力した数字を範囲に収める。数字でない値は下限にする
static float Clamp(float v, float lo, float hi) { return !(v >= lo) ? lo : v > hi ? hi : v; }

// 一度だけ実行してエントリを切る
bool RunOnce(MenuEntry *entry) {
    if (!entry->IsActivated())
        return false;
    entry->Disable();
    return IsSupportedBuild();
}

// ---------------------------------------------------------------------------
// ケーブとフック
// ---------------------------------------------------------------------------
#define COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

// ダメージ処理 0x499B20 → ケーブ（無敵 / ダメージ999999 / 吸収 / 死なない）
static CodePatch sDmgCave(kDmgCaveAddr, kDmgCave, COUNT_OF(kDmgCave));
static CodePatch sDmgHook(0x00499B20, {MakeBL(0x00499B20, kDmgCaveAddr)});
static PatchSet  sDmgSet{&sDmgCave, &sDmgHook};

// 会心判定 0x48DFA8〜0x48DFC0 → ケーブ
static CodePatch sCritCave(kCritCaveAddr, kCritCave, COUNT_OF(kCritCave));
static CodePatch sCritNop1(0x0048DFB0, {0xE320F000});
static CodePatch sCritHook(0x0048DFBC, {MakeBL(0x0048DFBC, kCritCaveAddr)});
static CodePatch sCritNop2(0x0048DFC0, {0xE320F000});
static PatchSet  sCritSet{&sCritCave, &sCritNop1, &sCritHook, &sCritNop2};

// 無反動: 移動コンポーネントの動作スロット処理 0x62F294 で、自分のスロットの状態を2に固定して開始処理を飛ばす。
// エフェクトはモーションのイベントで出るので、攻撃のエフェクトも出なくなる
static CodePatch sSlotCave(kSlotCaveAddr, kSlotCave, COUNT_OF(kSlotCave));
static CodePatch sSlotHook(0x0062F294, {MakeBL(0x0062F294, kSlotCaveAddr)});
static PatchSet  sNoRecoilSet{&sSlotCave, &sSlotHook};

// 攻撃判定タイマーの登録 (BL 0x3D7988) 3か所 → ケーブ（自分の技なら登録せず即コールバック）
static CodePatch sSkipCave(kSkipCaveAddr, kSkipCave, COUNT_OF(kSkipCave));
static CodePatch sSkipHook1(0x00491400, {MakeBL(0x00491400, kSkipCaveAddr)});
static CodePatch sSkipHook2(0x004B5C60, {MakeBL(0x004B5C60, kSkipCaveAddr)});
static CodePatch sSkipHook3(0x004BD494, {MakeBL(0x004BD494, kSkipCaveAddr)});
// 技の終了 0x4E31C0 の後片付けで、自分の技に付いた攻撃（ビームなど）を止めずに残す（モーションを速くしても消えない）
static CodePatch sKeepCave(kKeepCaveAddr, kKeepCave, COUNT_OF(kKeepCave));
static CodePatch sKeepHook1(0x004E3438, {MakeBL(0x004E3438, kKeepCaveEntry1)});
static CodePatch sKeepHook2(0x004E3528, {MakeBL(0x004E3528, kKeepCaveEntry2)});
// 技全体は記録+0x918 で ×N。段階4 で攻撃（0x4A40FC、ビーム・斬撃飛ばし）に渡す速度だけ ÷N して通常の速さに戻す
static CodePatch sAtkCave(kAtkCaveAddr, kAtkCave, COUNT_OF(kAtkCave));
static CodePatch sAtkHook(0x004E2C44, {MakeBL(0x004E2C44, kAtkCaveAddr)});
// 技の終了 0x4E31C0 の 0x4E33D8: 0x5C783C は技のモーションのアクションを止めて片付ける。このアクションが斬撃・ビームの
// エフェクトを動かしているので、×N で技が早く終わってもすぐには止めず、キーを覚えて kCleanupDelay フレーム後に
// 戦闘の毎フレーム処理（0x4E1BF4 の bl 0x4AB938）から止める（tools/exit.s。最大8件、あふれたら1件を先に止める）
static CodePatch sExitCave(kExitCaveAddr, kExitCave, COUNT_OF(kExitCave));
static CodePatch sExitHook(0x004E33D8, {MakeBL(0x004E33D8, kExitCaveAddr)});
static CodePatch sTickHook(0x004E1BF4, {MakeBL(0x004E1BF4, kExitTick)});
// 杖のチャージ: チャージ段階はタイマー（コールバック 0x4C9C68）で進む。待ち時間はアクションの印 +0x38 bit2 があると
// ÷N されないので、×N でも通常の速さだった。自分のチャージなら登録せずに段階をその場で進める（tools/charge.s）。
// 段階は同じ登録を通って次を作るので、最後の段階まで一気に進む
static CodePatch sChargeCave(kChargeCaveAddr, kChargeCave, COUNT_OF(kChargeCave));
static CodePatch sChargeHook1(0x004AD874, {MakeBL(0x004AD874, kChargeCaveAddr)});
static CodePatch sChargeHook2(0x004C9DF0, {MakeBL(0x004C9DF0, kChargeCaveAddr)});
// StartCmd 0x4E8150 は、要求が既存のコマンドを指すとき（要求+4）そのコマンドの速度（無ければ 1.0）で作り直す
// （0x5CE8D0）。杖のチャージを離したあとの攻撃はこの経路で、段階4 のモーション（0x49E04C）が 1.0 だった（実機）。
// 即技ONなら、ここでも記録 +0x918 を使う（自分だけ N。tools/reuse.s。ログ 0x8B8FC8）
static CodePatch sReuseCave(kReuseCaveAddr, kReuseCave, COUNT_OF(kReuseCave));
static CodePatch sReuseHook(0x004E8334, {MakeBL(0x004E8334, kReuseCaveAddr)});
// 段階4 0x49CE58 は、引いたコマンドの +0x5C を攻撃モーションの速度に使う。杖のチャージを離したあとの攻撃は
// reuse.s を入れても 1.0 で来た（実機）。自分のコマンドが 1.0 のままなら、ここで記録 +0x918 を入れる（tools/p4.s）
static CodePatch sP4Cave(kP4CaveAddr, kP4Cave, COUNT_OF(kP4Cave));
static CodePatch sP4Hook(0x0049CE94, {MakeBL(0x0049CE94, kP4CaveAddr)});
static PatchSet  sSkipSet{&sSkipCave, &sKeepCave, &sAtkCave, &sExitCave, &sChargeCave, &sReuseCave, &sP4Cave, &sSkipHook1,
                          &sSkipHook2, &sSkipHook3, &sKeepHook1, &sKeepHook2, &sAtkHook, &sExitHook, &sTickHook,
                          &sChargeHook1, &sChargeHook2, &sReuseHook, &sP4Hook};

// ---------------------------------------------------------------------------
// 移動・映像
// ---------------------------------------------------------------------------
static float sMoveStep = 12.0f;

static bool  sMoveLockCamera = true;  // 既定は固定あり（歯車から切り替え）

// カメラの向きに合わせた座標移動とムーンジャンプ（tools/move.s）。ゲームの処理の中で動かす
//   0x6380F4: プレイヤーの入力。十字キーを移動に使い、上昇・下降中は地面への吸着（+0x13C bit3）を切る
//   0x650314: カメラの向きの書き込み。動かしている間は止める
//   0x6536D0 / 0x656EF0: カメラの入力（下 = リセット、上 = ズーム、左右 = 回転）。修飾キーを押している間は十字キーを渡さない
static CodePatch sMoveCave(kMoveCaveAddr, kMoveCave, COUNT_OF(kMoveCave));
static CodePatch sMoveHook1(0x006380F4, {MakeBL(0x006380F4, kMoveCaveAddr)});
static CodePatch sMoveHook2(0x00650314, {MakeB(0x00650314, kMoveCaveCam)});
static CodePatch sMoveHook3(0x006536D0, {MakeB(0x006536D0, kMoveCaveInput1)});
static CodePatch sMoveHook4(0x00656EF0, {MakeB(0x00656EF0, kMoveCaveInput2)});
//   0x3E5F8C: 地図の今いるマスを開ける処理。座標を置いたフレームは飛ばされるので、座標移動で動かした時は開けさせる
//             中継 0x7924F8（タッチワープの中継の後、aggro 0x792500 の手前）→ Sources/Map.s
extern "C" void sw_map_moved();
static constexpr u32 kMoveMapRelay = 0x007924F8;
static CodePatch sMoveMapRelay(kMoveMapRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_map_moved)});
static CodePatch sMoveHook5(0x003E5F8C, {MakeBL(0x003E5F8C, kMoveMapRelay)});
static PatchSet  sMoveSet{&sMoveHook1, &sMoveHook2, &sMoveHook3, &sMoveHook4, &sMoveHook5};
static bool      sMoveOn = false;

// 修飾キーをゲームのパッドのビットにする。ゲームに見えないかもしれないキー（ZL / ZR など）を含むときは、
// プラグインで見て「押している = 0（常に一致）/ いない = ~0（一致しない）」にする
static u32 MoveModifierMask(Hotkey &hk) {
    static const struct { u32 key, bit; } kMap[] = {
        {Key::A, 1 << 6}, {Key::B, 1 << 7}, {Key::X, 1 << 8}, {Key::Y, 1 << 9}, {Key::L, 1 << 10}, {Key::R, 1 << 11},
        {Key::Start, 1 << 4}};
    u32 rest = hk.GetKeys(), mask = 0;
    for (const auto &m : kMap) {
        if (rest & m.key) {
            mask |= m.bit;
            rest &= ~m.key;
        }
    }
    if (rest == 0 && mask != 0)
        return mask;
    return hk.IsDown() ? 0 : 0xFFFFFFFF;
}

void CoordinateMove(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        // Hotkeys[0] = 水平移動の修飾キー、[1] = 上昇、[2] = 下降
        Process::WriteFloat(Addr::MoveStep, sMoveStep);
        Process::WriteFloat(Addr::MoveRise, sMoveStep * (11.0f / 12.0f));
        Process::Write32(Addr::MoveLock, sMoveLockCamera ? 2 : 0);
        Process::Write32(Addr::MoveMask, MoveModifierMask(entry->Hotkeys[0]));
        if (!sMoveOn) {
            Process::Write32(Addr::MoveHold, 0);
            Process::Write32(Addr::MoveSnap, 0);
            Process::Write32(Addr::MoveUp, 0);
            Process::Write32(Addr::MoveDown, 0);
            Process::Write32(Addr::MoveMoved, 0);
            // ケーブは OFF でも残す（ゲームがケーブの中を実行している最中に消さないため）。外すのはフックだけ
            if (!sMoveCave.Apply() || !sMoveMapRelay.Apply())
                return;
        }
        if (entry->Hotkeys[1].IsDown())
            Process::Write32(Addr::MoveUp, 2);
        if (entry->Hotkeys[2].IsDown())
            Process::Write32(Addr::MoveDown, 2);
    }
    const bool wasOn = sMoveOn;
    PatchToggle(entry, sMoveSet, sMoveOn);
    if (wasOn && !sMoveOn) {
        // 上昇・下降の途中で OFF にしたときは、切っていた地面への吸着を戻す
        u32 obj = 0;
        u8  flags = 0;
        if (Process::Read32(Addr::MoveSnap, obj) && obj != 0 && Process::Read8(obj + 0x13C, flags))
            Process::Write8(obj + 0x13C, flags | 8);
        Process::Write32(Addr::MoveSnap, 0);
    }
}

static void UpdateMoveSuffix(MenuEntry *entry) {
    SetEntrySuffix(entry, Utils::Format("%.1f・カメラ%s", sMoveStep, sMoveLockCamera ? "固定" : "自由"));
}

void CoordinateMoveMenu(MenuEntry *entry) {
    int c = Keyboard("座標移動の設定",
                     {Utils::Format("移動量（今 %.1f）", sMoveStep),
                      sMoveLockCamera ? "カメラ固定: あり（今）→ なしにする" : "カメラ固定: なし（今）→ ありにする"})
                .Open();
    if (c == 0) {
        float v = sMoveStep;
        if (Keyboard("1フレームに動く距離（0.1〜100、通常 12.0）").Open(v, sMoveStep) >= 0)
            sMoveStep = Clamp(v, 0.1f, 100.0f);
    } else if (c == 1) {
        sMoveLockCamera = !sMoveLockCamera;
    }
    UpdateMoveSuffix(entry);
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

// エンティティ貫通 → 中継 0x792EF4〜0x792EFB → Sources/Ghost.s。中継は OFF でも残す
extern "C" void sw_ghost();
static constexpr u32 kGhostRelay = 0x00792EF4;
static CodePatch sGhostRelay(kGhostRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_ghost)});
static CodePatch sGhostHook(0x004391D0, {MakeBL(0x004391D0, kGhostRelay)});
static PatchSet  sGhostSet{&sGhostHook};
static bool      sGhostOn = false;
void EntityThrough(MenuEntry *entry) {
    if (!IsSupportedBuild() || (entry->IsActivated() && !sGhostRelay.Apply()))
        return;
    PatchToggle(entry, sGhostSet, sGhostOn);
}

static CodePatch sCamera(0x00123A54, {0xEA000071});
static PatchSet  sCameraSet{&sCamera};
static bool      sCameraOn = false;
void CameraSwitch(MenuEntry *entry) { PatchToggle(entry, sCameraSet, sCameraOn); }

// 移動速度: 座標に足す量だけを変える（MoveSpeed.s）。
// v1.0.165 までは 0x636354 の定数 1.0 を書き換えていた。同じ定数がモーションの再生の速さにも使われるので、足まで速く動いていた
extern "C" void sw_move_speed();
extern "C" { float sw_move_scale = 2.0f; }
static constexpr u32 kMoveSpeedRelay = 0x00792E6C;
static CodePatch sMoveSpeedRelay(kMoveSpeedRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_move_speed)});
static CodePatch sMoveSpeedHook(0x00636B88, {MakeBL(0x00636B88, kMoveSpeedRelay)});
static PatchSet  sMoveSpeedSet{&sMoveSpeedHook};
static bool      sMoveSpeedOn = false;
void MoveSpeed(MenuEntry *entry) {
    if (!IsSupportedBuild() || (entry->IsActivated() && !sMoveSpeedRelay.Apply()))
        return;
    PatchToggle(entry, sMoveSpeedSet, sMoveSpeedOn);
}
void MoveSpeedMenu(MenuEntry *entry) {
    float v = sw_move_scale;
    if (Keyboard("移動速度の倍率（0.1〜10、通常 1.0）").Open(v, sw_move_scale) < 0)
        return;
    v = Clamp(v, 0.1f, 10.0f);
    sw_move_scale = v;
    SetEntrySuffix(entry, Utils::Format("×%.1f", v));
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
    if (chara && Process::Read32(chara + 0x60, maxHp))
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
void NoRecoil(MenuEntry *entry) { FlagToggle(entry, sNoRecoilSet, sNoRecoilOn, Addr::FlagNoRecoil); }

// 即技発動: 攻撃判定を即出す + 技全体（モーションは最初から最後まで）を sSkillSpeed 倍。攻撃は通常速度
static float sSkillSpeed = 15.0f;
static bool  sInstantOn = false;
// 攻撃（0x4A40FC。ビーム・斬撃飛ばし・杖のチャージ攻撃）も ×N にするか。true（既定）なら atk.s のフックを外す。
// 技の終了後の片付けを遅らせる exit.s / tick があるので、×N でもビームは消えない（実機 v1.0.65）。
// atk.s で通常速度に戻すと、杖のチャージ攻撃の見た目が通常速度になる
static bool  sAtkAtN = true;
void InstantSkill(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    Process::WriteFloat(Addr::InstantMotionSpeed, sSkillSpeed);
    Process::Write32(Addr::InstantCleanupDelay, 120); // 技の終了から片付けまでのフレーム数
    FlagToggle(entry, sSkipSet, sInstantOn, Addr::FlagInstant);
    if (entry->IsActivated()) {
        if (sAtkAtN) sAtkHook.Restore();
        else sAtkHook.Apply();
    }
    u32 rec = GetPlayerRecord();
    if (rec)
        Process::WriteFloat(rec + 0x918, entry->IsActivated() ? sSkillSpeed : 1.0f);
}

void InstantSkillMenu(MenuEntry *entry) {
    int m = Keyboard("即技発動", {"技モーションの再生速度", sAtkAtN ? "攻撃の速さ: ×N（今）→ 通常速度にする"
                                                                   : "攻撃の速さ: 通常速度（今）→ ×N にする"}).Open();
    if (m < 0)
        return;
    if (m == 1) {
        sAtkAtN = !sAtkAtN;
        return;
    }
    float v = sSkillSpeed;
    if (Keyboard("技モーションの再生速度（1〜30、標準 15.0）").Open(v, sSkillSpeed) >= 0) {
        sSkillSpeed = Clamp(v, 1.0f, 30.0f);
        SetEntrySuffix(entry, Utils::Format("×%.3g", sSkillSpeed));
    }
}

static CodePatch sCooldown1(0x004D00DC, {0xE3A00001});
static CodePatch sCooldown2(0x004D1014, {0xE3A00001});
// 見た目の技ゲージ（HUD 0x4B2B00付近）：残りクールタイム 0x6D8B98 の BL を vsub.f32 s0,s0,s0 (= 0.0) に。
// HUD は 経過 = (最大 - 残り)*k、経過 >= 最大*k で満タン表示なので、常に満タンになる。
// 0x6D8B98 自体は AI(0x505914) / 同期(0x5067DC) も使うので、HUD の2か所だけ差し替える
static CodePatch sCooldownHud1(0x004B2CF4, {0xEE300A40});
static CodePatch sCooldownHud2(0x004B2F58, {0xEE300A40});
// 実機（v1.0.90）: 上の2か所だけでは技ゲージは普通に減った。見た目のゲージは残り時間ではなく、ゲージ値
// 0x6D8C04（マップ +0xD14 のエントリ +8、無ければ設定 +0xDC = 最大）で描いている。HUD がこれを読む4か所
// （0x4A0EB4 / 0x4B2C44 / 0x4B2E6C / 0x4BADC8）を、常に最大（[0x4EB904()+0xDC]）を返すケーブへ。
// 0x6D8C04 自体は GetActGaugeRate（0x5E0208）や AI（0x430D04 / 0x6E2408）も使うので触らない。
// ケーブ 0x7924C0〜0x7924CF（keep 0x7924B4 の後の空き）
static constexpr u32 kGaugeMaxCave = 0x007924C0;
static CodePatch sGaugeMaxCave(kGaugeMaxCave, {0xE92D4010,    // push {r4,lr}
                                               0xEBF5650E,    // bl 0x4EB904
                                               0xED900A37,    // vldr s0,[r0,#0xDC]
                                               0xE8BD8010});  // pop {r4,pc}
static CodePatch sGaugeMax1(0x004A0EB4, {MakeBL(0x004A0EB4, kGaugeMaxCave)});
static CodePatch sGaugeMax2(0x004B2C44, {MakeBL(0x004B2C44, kGaugeMaxCave)});
static CodePatch sGaugeMax3(0x004B2E6C, {MakeBL(0x004B2E6C, kGaugeMaxCave)});
static CodePatch sGaugeMax4(0x004BADC8, {MakeBL(0x004BADC8, kGaugeMaxCave)});
static PatchSet  sCooldownSet{&sCooldown1,    &sCooldown2,    &sCooldownHud1, &sCooldownHud2, &sGaugeMaxCave,
                              &sGaugeMax1,    &sGaugeMax2,    &sGaugeMax3,    &sGaugeMax4};
static bool      sCooldownOn = false;
void NoCooldown(MenuEntry *entry) { PatchToggle(entry, sCooldownSet, sCooldownOn); }

// 押した瞬間に最大タメの技を出す: 0x4E6EA0 → 中継 0x792E64 → Sources/Charge.s。中継は OFF でも残す
extern "C" void sw_charge_fire();
static constexpr u32 kChargeRelay = 0x00792E64;
static CodePatch sChargeRelay(kChargeRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_charge_fire)});
static CodePatch sChargeHook(0x004E6EA0, {MakeBL(0x004E6EA0, kChargeRelay)});
static PatchSet  sChargeSet{&sChargeHook};
static bool      sChargeOn = false;
void NoCharge(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated() && !sChargeOn && !sChargeRelay.Apply())
        return;
    PatchToggle(entry, sChargeSet, sChargeOn);
}

void MaxJaraBreak(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 chara = GetPlayerChara();
    u16 max = 0;
    if (chara && Process::Read16(chara + 0x52, max))
        Process::Write16(chara + 0x1970, max);
}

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

// ---------------------------------------------------------------------------
// プレイヤー
// ---------------------------------------------------------------------------
static u32 sMoney = 99999999;
void SetMoney(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(Addr::Money, sMoney);
}

void SetMoneyMenu(MenuEntry *entry) {
    int r = Keyboard("ギラン", {"金額を入力（0〜99999999）", "表示しない（限界値 FFFFFFFF）"}).Open();
    if (r < 0)
        return;
    if (r == 1) {
        sMoney = 0xFFFFFFFF;
        SetEntrySuffix(entry, "表示しない");
        return;
    }
    u32 v = sMoney > 99999999 ? 99999999 : sMoney;
    Keyboard kb("ギラン（0〜99999999）");
    kb.IsHexadecimal(false);
    if (kb.Open(v, v) >= 0) {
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
void ItemExclusive(MenuEntry *entry);
void NoItemConsume(MenuEntry *entry) {
    ItemExclusive(entry);
    PatchToggle(entry, sItemConsumeSet, sItemConsumeOn);
}

// 全スナックステータス: ⚙️ で値を入れて、所持スナック全部に一度だけ書く。
// 書く場所と形は AR コード（Addr::Snacks + i*0x60 の +0x00..+0x10 に 0x0000FFFF）のまま、値だけ入力値にする
static u32 sSnackStat = 9999;
void SnackStatusMenu(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    Keyboard kb("全スナックステータス（0〜9999）");
    kb.IsHexadecimal(false);
    u32 v = sSnackStat;
    if (kb.Open(v, sSnackStat) < 0) return;
    if (v > 9999) v = 9999;
    sSnackStat = v;
    for (u32 i = 0; i < 0x12B; i++) {
        const u32 base = Addr::Snacks + i * 0x60;
        for (u32 off = 0; off <= 0x10; off += 4)
            Process::Write32(base + off, v);
    }
    SetEntrySuffix(entry, std::to_string(v));
    OSD::Notify(Utils::Format("Snack stats -> %u", v));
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

// ---------------------------------------------------------------------------
// ROM パッチ（ON で当てて OFF で戻す）。エントリの Arg に CodePatch を持たせる
// ---------------------------------------------------------------------------
static void PatchEntryFunc(MenuEntry *e) {
    if (!IsSupportedBuild())
        return;
    auto *patch = reinterpret_cast<CodePatch *>(e->GetArg());
    if (e->IsActivated())
        patch->Apply();
    else
        patch->Restore();
}

MenuEntry *MakePatchEntry(const std::string &name, u32 address, std::initializer_list<u32> words,
                          const std::string &note) {
    MenuEntry *entry = new MenuEntry(name, PatchEntryFunc, note);
    entry->SetArg(new CodePatch(address, words));
    return entry;
}

static MenuEntry *sItem999Entry = nullptr;

// FD 型のコード（D3 アドレス + FD サイズ）: 中身をケーブに置き、そのアドレスの命令を BL でケーブへ飛ばす。
// ケーブは 0x792600〜0x79276F に順番に割り当てる（0x792770 からは tools/move.s。
// 今の割り当てでちょうど使い切っているので、フックを足すときは別の空きを使う）
static u32 sNextHookCave = 0x00792600;

struct HookEntryData {
    CodePatch *cave;
    CodePatch *hook;
};

static void HookEntryFunc(MenuEntry *e) {
    if (!IsSupportedBuild())
        return;
    if (e == sItem999Entry)
        ItemExclusive(e);
    auto *d = reinterpret_cast<HookEntryData *>(e->GetArg());
    if (e->IsActivated()) {
        d->cave->Apply();
        d->hook->Apply();
    } else {
        d->hook->Restore();
        d->cave->Restore();
    }
}

u32 AllocHookCave(u32 bytes) {
    const u32 cave = sNextHookCave;
    sNextHookCave += ((bytes + 0xF) & ~0xFu);
    return cave;
}

MenuEntry *MakeHookEntry(const std::string &name, u32 site, std::initializer_list<u32> body,
                         const std::string &note) {
    u32 cave = sNextHookCave;
    sNextHookCave += ((body.size() * 4 + 0xF) & ~0xFu);
    auto *d = new HookEntryData{new CodePatch(cave, body), new CodePatch(site, {MakeBL(site, cave)})};
    MenuEntry *entry = new MenuEntry(name, HookEntryFunc, note);
    entry->SetArg(d);
    return entry;
}

// AXYボタン長押しで自動連打: 押した瞬間の判定 (BL 0x7004B8) を押している間の判定 (BL 0x7003DC) に差し替える
static CodePatch sRapid1(0x004FE5E8, {0xEB08077B});
static CodePatch sRapid2(0x004FE610, {0xEB080771});
static CodePatch sRapid3(0x004FE62C, {0xEB08076A});
static PatchSet  sRapidSet{&sRapid1, &sRapid2, &sRapid3};
static bool      sRapidOn = false;
void AutoRapid(MenuEntry *entry) { PatchToggle(entry, sRapidSet, sRapidOn); }

// 通常攻撃斬撃になる: 特別版ムラマサカリバーの飛ぶ斬撃（描画も込み。tools/slash.s）
//   0x4E72B0: 剣の3段 → 斬撃付きの行動への差し替え。条件を「特性10がある」から「味方」（記録+4 の bit0-1）に替える
//   0x4E1C24: 戦闘の毎フレーム。60フレーム待って、まだの味方の斬撃のエフェクトを読み込む
//   0x49F0D4 / 0x4CC908: キャラの読み込みで「まだ」に戻し、キャラの解放で一緒に解放する
static CodePatch sSlashCave1(kSlashScanAddr, kSlashScan, COUNT_OF(kSlashScan));
static CodePatch sSlashCave2(kSlashLoadCaveAddr, kSlashLoadCave, COUNT_OF(kSlashLoadCave));
static CodePatch sSlashFree(kSlashFreeAddr, kSlashFree, COUNT_OF(kSlashFree));
static CodePatch sSlashLoad(kSlashLoadAddr, kSlashLoad, COUNT_OF(kSlashLoad));
static CodePatch sSlashTick(0x004E1C24, {MakeBL(0x004E1C24, kSlashScanAddr)});
static CodePatch sSlashAction(0x004E72B0, {
    0xE5D40004, // ldrb r0,[r4,#4]
    0xE2000003, // and  r0,r0,#3
    0xE320F000, 0xE320F000,
});
static PatchSet  sSlashSet{&sSlashFree, &sSlashLoad, &sSlashTick, &sSlashAction};
static bool      sSlashOn = false;
void FlyingSlash(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated() && !sSlashOn) {
        // ケーブは OFF でも残す（座標移動と同じ）。外すのは元の処理への書き換えだけ
        if (!sSlashCave1.Apply() || !sSlashCave2.Apply())
            return;
        Process::Write32(Addr::SlashLoaded, 0);
        Process::Write32(Addr::SlashWait, 0);
    }
    PatchToggle(entry, sSlashSet, sSlashOn);
}

// 伏魔御廚子（Sources/Shrine.s）。本体はプラグインの中。ゲーム側は、書き換えた 1 命令 → 2 語の中継（ldr pc,[pc,#-4]; 行き先）→ 本体
//   0x4E7318: 剣の3段を振った     0x5C7BF8: 斬撃の生成（見た目を控える）  0x4E1C88: 戦闘の毎フレーム
//   0x4B64DC: ダメージを捨てる判定の手前（自分のダメージだけ飛び越える）  0x48FD94: 自分が当てた技を控える
// 一度入れたら外さない。OFF にすると印（+8）が切れて、出ている斬撃を片付けてから休む
extern "C" {
    void sw_shrine_swing();
    void sw_shrine_cap();
    void sw_shrine_tick();
    void sw_shrine_hit();
    void sw_shrine_dmg();
}
struct ShrineHook {
    u32 site, orig, relay;
    void (*stub)();
    bool call; // true = BL
};
static const ShrineHook kShrineHooks[] = { // 中継: 0x79251C〜0x79253B（aggro の後、reuse の手前）、0x792EE4〜0x792EEB（atk の後）
    {0x005C7BF8, 0xE92D4FF0, 0x0079251C, sw_shrine_cap,   false},
    {0x0048FD94, 0xEDC4DA0A, 0x00792524, sw_shrine_dmg,   true},
    {0x004B64DC, 0x0A00012A, 0x0079252C, sw_shrine_hit,   false},
    {0x004E1C88, MakeBL(0x004E1C88, 0x004DCEB0), 0x00792534, sw_shrine_tick,  true},
    {0x004E7318, MakeBL(0x004E7318, 0x00494754), 0x00792EE4, sw_shrine_swing, true},
};
bool InstallShrine(void) {
    static bool done = false;
    if (done)
        return true;
    for (const ShrineHook &h : kShrineHooks) {
        u32 v = 0;
        if (!Process::Read32(h.site, v) || v != h.orig)
            return false;
    }
    for (u32 a = Addr::ShrineState; a < Addr::ShrineStateEnd; a += 4)
        Process::Write32(a, 0);
    for (const ShrineHook &h : kShrineHooks) {
        u32 relay[2] = {0xE51FF004, reinterpret_cast<u32>(h.stub)};
        if (!Process::Patch(h.relay, relay, sizeof(relay)))
            return false;
    }
    for (const ShrineHook &h : kShrineHooks) {
        if (!Process::Patch(h.site, h.call ? MakeBL(h.site, h.relay) : MakeB(h.site, h.relay)))
            return false;
    }
    done = true;
    return true;
}
void MalevolentShrine(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated() && InstallShrine())
        Process::Write32(Addr::ShrineState + 8, 30);
}

// 地図関連コード
//   地図: 0x3E5FBC → 中継 0x7924D0〜0x7924D7（ゲージ 0x7924CF の後、aggro 0x792500 の手前）→ Sources/Map.s。中継は OFF でも残す
//   宝箱・罠: 毎フレームの 0x4AFC20 の能力判定（5 番 = 宝箱、6 番 = 罠）を、いつも「ある」側に通す
extern "C" void sw_map_reveal();
static constexpr u32 kMapRelayAddr = 0x007924D0;
static CodePatch sMapRelay(kMapRelayAddr, {0xE51FF004, reinterpret_cast<u32>(&sw_map_reveal)});
static CodePatch sMapHook(0x003E5FBC, {MakeBL(0x003E5FBC, kMapRelayAddr)});
static CodePatch sChestHook(0x004AFFBC, {0xE320F000});
static CodePatch sTrapHook(0x004AFD90, {MakeB(0x004AFD90, 0x004AFDCC)});
static PatchSet  sMapSet{&sMapHook};
static PatchSet  sChestSet{&sChestHook};
static PatchSet  sTrapSet{&sTrapHook};
static bool      sMapOn = false, sChestOn = false, sTrapOn = false;
void RevealMap(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated() && !sMapOn && !sMapRelay.Apply())
        return;
    PatchToggle(entry, sMapSet, sMapOn);
}
void RevealChests(MenuEntry *entry) { PatchToggle(entry, sChestSet, sChestOn); }
void RevealTraps(MenuEntry *entry)  { PatchToggle(entry, sTrapSet, sTrapOn); }

// 宝箱（Sources/Chest.s）。中継 0x7923E8〜0x7923FF（斬撃 0x7923E7 の後、keep 0x792400 の手前）。中継は OFF でも残す
//   敵の持ち物: 0x61A460 敵を出す要求に印を付ける → 鍵 / 宝箱のモデルはゲームが付ける。0x42D4E0 倒した時の宝箱の種類
//   回避で宝箱・アイテム: 0x4D1280 ダンジョンで技・回避の要求が通ったか見る所
extern "C" void sw_carry_spawn();
extern "C" void sw_carry_drop();
extern "C" void sw_dodge_drop();
extern "C" u32  sw_carry_mode, sw_carry_kind, sw_dodge_type, sw_dodge_chest, sw_dodge_item;
static CodePatch sCarryRelay(0x007923E8, {0xE51FF004, reinterpret_cast<u32>(&sw_carry_spawn),
                                          0xE51FF004, reinterpret_cast<u32>(&sw_carry_drop)});
static CodePatch sDodgeRelay(0x007923F8, {0xE51FF004, reinterpret_cast<u32>(&sw_dodge_drop)});
static CodePatch sCarryHook1(0x0061A460, {MakeBL(0x0061A460, 0x007923E8)});
static CodePatch sCarryHook2(0x0042D4E0, {MakeBL(0x0042D4E0, 0x007923F0)});
static CodePatch sCarryModel(0x004B4E74, {0xE5901008}); // 背負うモデルの表 0x808090 の 5 番（敵の宝箱）→ 2 番（魔王宝箱）
static CodePatch sDodgeHook(0x004D1280, {MakeBL(0x004D1280, 0x007923F8)});
// 魔王宝箱を開けた時の中身 0x4D69D8〜: ミッションの報酬 0x4ECD48() が 0 なら、普通の宝箱の選び方 0x4D6A5C へ（元は ID 0 のまま渡す）
static CodePatch sMaouOpen(0x004D69D8, {MakeBL(0x004D69D8, 0x004ECD48), 0xE3500000 /* cmp r0,#0 */, 0x0A00001D /* beq 0x4D6A5C */,
                                        0xE58D0048 /* str r0,[sp,#0x48] */, 0xE3A00001 /* mov r0,#1 */,
                                        0xE5CD004D /* strb r0,[sp,#0x4d] */, 0xE5CD004C /* strb r0,[sp,#0x4c] */});
static PatchSet  sCarrySet{&sCarryHook1};
static PatchSet  sDodgeSet{&sDodgeHook};
static bool      sCarryOn = false, sDodgeOn = false, sDodgeItemOn = false;
void EnemyCarry(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    // 0x42D4E0 は OFF でも残す（ON の間に出た敵を、OFF にした後に倒した時のため）
    if (entry->IsActivated() && !sCarryOn && (!sCarryRelay.Apply() || !sCarryHook2.Apply()))
        return;
    PatchToggle(entry, sCarrySet, sCarryOn);
    sw_carry_kind = sCarryOn ? sw_carry_mode : 1;
    bool maou     = sw_carry_kind == 2;
    if (maou && !sCarryModel.IsApplied())
        sCarryModel.Apply();
    else if (!maou && sCarryModel.IsApplied())
        sCarryModel.Restore();
}
void EnemyCarryMenu(MenuEntry *entry) {
    static const char *const kNames[] = {"鍵", "宝箱", "魔王宝箱"};
    int c = Keyboard("敵モンスター全員に持たせる物", {"鍵", "宝箱", "魔王宝箱"}).Open();
    if (c < 0)
        return;
    sw_carry_mode = c;
    SetEntrySuffix(entry, Cyan(kNames[c]));
}
static void DodgeToggle(MenuEntry *entry, bool &on, u32 &flag) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated() && !on && !sDodgeRelay.Apply())
        return;
    PatchToggle(entry, sDodgeSet, on);
    flag = on;
}
void DodgeChest(MenuEntry *entry) {
    // OFF でも残す（ON の間に出した魔王宝箱を、後で開けた時のため）
    if (IsSupportedBuild() && entry->IsActivated() && !sMaouOpen.IsApplied() && !sMaouOpen.Apply())
        return;
    DodgeToggle(entry, sDodgeOn, sw_dodge_chest);
}
void DodgeItem(MenuEntry *entry)  { DodgeToggle(entry, sDodgeItemOn, sw_dodge_item); }
void DodgeChestMenu(MenuEntry *entry) {
    static const struct { const char *name; u32 type; } kTypes[] = {
        {"宝箱", 0}, {"ルーレット宝箱", 3}, {"スナックジャンボ宝箱", 1}, {"エスケープ宝箱", 4}, {"魔王宝箱", 2}};
    int c = Keyboard("回避で出す宝箱",
                     {"宝箱", "ルーレット宝箱", "スナックジャンボ宝箱", "エスケープ宝箱", "魔王宝箱"}).Open();
    if (c < 0)
        return;
    sw_dodge_type = kTypes[c].type;
    SetEntrySuffix(entry, Cyan(kTypes[c].name));
}

// タッチワープ → 中継 0x7924D8〜0x7924F7 → Sources/Warp.s。中継は OFF でも残す
//   0x4E1D14（bl 0x4AFC20）戦闘の毎フレーム。残り3つは、ゲームのボタン・メニューの処理が動いた印を付けて、そのタッチではワープしない
//   0x6A61E8（bl 0x1364C0）画面の部品の処理、0x664AA4（bl 0x6A62BC）メニューの項目の決定、0x4FEB08（mov r0, r8）戦闘の下画面のボタン
extern "C" void sw_touch_warp();
extern "C" void sw_warp_part();
extern "C" void sw_warp_item();
extern "C" void sw_warp_button();
extern "C" u32  sw_warp_state[5];
static constexpr u32 kWarpRelayAddr = 0x007924D8;
static CodePatch sWarpRelay(kWarpRelayAddr, {0xE51FF004, reinterpret_cast<u32>(&sw_touch_warp),
                                             0xE51FF004, reinterpret_cast<u32>(&sw_warp_part),
                                             0xE51FF004, reinterpret_cast<u32>(&sw_warp_item),
                                             0xE51FF004, reinterpret_cast<u32>(&sw_warp_button)});
static CodePatch sWarpHook(0x004E1D14, {MakeBL(0x004E1D14, kWarpRelayAddr)});
static CodePatch sWarpPart(0x006A61E8, {MakeBL(0x006A61E8, kWarpRelayAddr + 8)});
static CodePatch sWarpItem(0x00664AA4, {MakeBL(0x00664AA4, kWarpRelayAddr + 16)});
static CodePatch sWarpButton(0x004FEB08, {MakeB(0x004FEB08, kWarpRelayAddr + 24)});
static PatchSet  sWarpSet{&sWarpPart, &sWarpItem, &sWarpButton, &sWarpHook};
static bool      sWarpOn = false;
void TouchWarp(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated() && !sWarpOn) {
        if (!sWarpRelay.Apply())
            return;
        for (u32 &v : sw_warp_state)
            v = 0;
    }
    PatchToggle(entry, sWarpSet, sWarpOn);
}

// ---------------------------------------------------------------------------
// 能力値（自分のキャラ +オフセット に毎フレーム書く。元はキャラ更新 0x4CDE54 フックのコード）
// ---------------------------------------------------------------------------
static void CharaFloat(MenuEntry *entry, u32 offset, float value) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 chara = GetPlayerChara();
    if (chara)
        Process::WriteFloat(chara + offset, value);
}

void HighCritRate(MenuEntry *entry)     { CharaFloat(entry, 0xA8, 1000.0f); }
void HighCritPower(MenuEntry *entry)    { CharaFloat(entry, 0xAC, 1000.0f); }
void FastSnackBar(MenuEntry *entry)     { CharaFloat(entry, 0xB4, 1000000.0f); }

// 全ての敵が向かって来る: キャラ更新 0x4CDE54（元 str r0,[sp]）で [r5+0x11] |= 2
static const u32 kAggroCave[] = {
    0xE58D0000, // str   r0,[sp]        元の命令
    0xE52D2004, // push  {r2}
    0xE5D52011, // ldrb  r2,[r5,#0x11]
    0xE3822002, // orr   r2,r2,#2
    0xE5C52011, // strb  r2,[r5,#0x11]
    0xE49D2004, // pop   {r2}
    0xE12FFF1E, // bx    lr
};
static constexpr u32 kAggroCaveAddr = 0x00792500;
static CodePatch sAggroCave(kAggroCaveAddr, kAggroCave, COUNT_OF(kAggroCave));
static CodePatch sAggroHook(0x004CDE54, {MakeBL(0x004CDE54, kAggroCaveAddr)});
static PatchSet  sAggroSet{&sAggroCave, &sAggroHook};
static bool      sAggroOn = false;
void AllEnemiesAggro(MenuEntry *entry) { PatchToggle(entry, sAggroSet, sAggroOn); }

// カルボナーラポイント（ギランからの相対位置で推定: 0x0C393840 - 0x0C382AB8 = +0x10D88）
void MaxCarbonara(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(Addr::Money + 0x10D88, 999999);
}

// ---------------------------------------------------------------------------
// 理想の構成から追加したコード
// ---------------------------------------------------------------------------

// 回転: ホットキーを押している間、向き 0x0BF43460（float、固定ヒープ）に +0.75
void Rotate(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated() && entry->Hotkeys[0].IsDown())
        AddFloat(0x0BF43460, 0.75f);
}

// 空中歩行: 0x0BF43570 = 0（元はスタック経由のポインタ。固定アドレスに置換、未検証）
void AirWalk(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(0x0BF43570, 0);
}

// 上画面・下画面真っ黒（固定ヒープの float に -1.0）
void BlackTopScreen(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(0x0BBE9984, 0xBF800000);
}
void BlackBottomScreen(MenuEntry *entry) {
    if (IsSupportedBuild() && entry->IsActivated())
        Process::Write32(0x0BBE9A10, 0xBF800000);
}

// 世界がバグる: 0x858540（bss）= 0x30F85B00。OFF で元の値に戻す
void WorldGlitch(MenuEntry *entry) {
    static bool saved = false;
    static u32  original = 0;
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        if (!saved)
            saved = Process::Read32(0x00858540, original);
        Process::Write32(0x00858540, 0x30F85B00);
    } else if (saved) {
        Process::Write32(0x00858540, original);
        saved = false;
    }
}

// 攻撃効かない: [0x0BFE4ED8] + 0x524 = 0x800（固定ヒープのポインタ、未検証）
void NoDamageTaken(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 p = 0;
    if (Process::Read32(0x0BFE4ED8, p) && p)
        Process::Write32(p + 0x524, 0x800);
}

// グレイトポイントMAX: バトル用ステータス + 0x2740 = 300（深淵ダンジョンのみ）
void MaxGreatPoint(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    u32 base = 0;
    if (Process::Read32(Addr::BattleStatus, base) && base)
        Process::Write32(base + 0x2740, 300);
}

// フレン度MAX: 0x0BE92A2C から 0xD7 件（2バイトおき）に 0xFF、最後に 0x0BE92BC4 = 0x001C001A（固定ヒープ）
void MaxFriendship(MenuEntry *entry) {
    if (!IsSupportedBuild() || !entry->IsActivated())
        return;
    for (u32 i = 0; i < 0xD7; i++)
        Process::Write8(0x0BE92A2C + i * 2, 0xFF);
    Process::Write32(0x0BE92BC4, 0x001C001A);
}

// アイテムが減らない（0x5151E4 を mov r1,r1）と アイテム使用後999（0x5151E4 を BL ケーブ）は同じ場所なので、
// 片方を ON にしたらもう片方を OFF にする
static MenuEntry *sItemNoConsumeEntry = nullptr;
void RegisterItemEntries(MenuEntry *noConsume, MenuEntry *use999) {
    sItemNoConsumeEntry = noConsume;
    sItem999Entry = use999;
}
void ItemExclusive(MenuEntry *entry) {
    if (!entry->IsActivated())
        return;
    MenuEntry *other = (entry == sItemNoConsumeEntry) ? sItem999Entry : sItemNoConsumeEntry;
    if (other == nullptr || !other->IsActivated())
        return;
    // 自分のパッチを当てる前に、相手のパッチをその場で外してから OFF にする
    if (other == sItem999Entry) {
        auto *d = reinterpret_cast<HookEntryData *>(other->GetArg());
        d->hook->Restore();
        d->cave->Restore();
    } else if (sItemConsumeOn) {
        sItemConsumeSet.Release();
        sItemConsumeOn = false;
    }
    other->Disable();
}
} // namespace SW

// ---------------------------------------------------------------------------
// 選択肢グループ（ゲームスピード×1/×2…のように、同じグループでは1つだけ ON）
// ---------------------------------------------------------------------------
namespace SW {
using namespace CTRPluginFramework;

enum class ChoiceKind { GameSpeed, Fps, Money, ItemCount, MaterialCount, Fairypon };

// 選択肢は 1 エントリにまとめ、値は歯車（設定）から選ぶ。名前の後ろに今の値を出す
struct SelectArg {
    ChoiceKind                                kind;
    std::vector<std::pair<std::string, u32>>  opts;
    size_t                                    sel;
    std::string                               baseName;
};

static void SelectFunc(MenuEntry *e) {
    if (!IsSupportedBuild())
        return;
    auto *a = reinterpret_cast<SelectArg *>(e->GetArg());
    const u32 value = a->opts[a->sel].second;
    const bool on = e->IsActivated();

    switch (a->kind) {
    case ChoiceKind::GameSpeed: {
        u32 app = GetApp();
        if (app)
            Process::Write32(app + 0xA68, on ? value : FloatBits(1.0f));
        break;
    }
    case ChoiceKind::Fps: {
        u32 app = GetApp();
        if (app)
            Process::Write32(app + 0x624, on ? value : 0x201);
        break;
    }
    case ChoiceKind::Money:
        if (on)
            Process::Write32(Addr::Money, value);
        break;
    case ChoiceKind::ItemCount:
        if (on)
            for (u32 i = 0; i < 0x4D; i++)
                Process::Write32(Addr::Items + i * 0x10, value);
        break;
    case ChoiceKind::MaterialCount:
        if (on)
            for (u32 i = 0; i < 0xDF; i++)
                Process::Write16(Addr::Materials + i * 0x10, static_cast<u16>(value));
        break;
    case ChoiceKind::Fairypon: {
        // フェアリポンを開いたときの遷移先 0x3F8FE0（元 0x7E4）
        static const u32 kOriginal = 0x000007E4;
        const u32 want = on ? value : kOriginal;
        u32 cur = 0;
        Process::Read32(0x003F8FE0, cur);
        if (cur != want)
            Process::Patch(0x003F8FE0, want);
        break;
    }
    }
}

static void SelectMenu(MenuEntry *e) {
    auto *a = reinterpret_cast<SelectArg *>(e->GetArg());
    std::vector<std::string> labels;
    for (size_t i = 0; i < a->opts.size(); ++i)
        labels.push_back((i == a->sel ? "> " : "  ") + a->opts[i].first);
    const int r = Keyboard(a->baseName + "\n値を選ぶ（ON 中ならすぐ反映）", labels).Open();
    if (r < 0)
        return;
    a->sel = static_cast<size_t>(r);
    SetEntrySuffix(e, a->opts[a->sel].first);
    SetGearConfigured(e);   // AsGearCheck のエントリだけに効く
}

MenuEntry *MakeSelectEntry(const std::string &name, int kind, const std::vector<std::pair<std::string, u32>> &opts,
                           size_t defaultIndex, const std::string &note) {
    MenuEntry *entry = new MenuEntry(name, SelectFunc, SelectMenu, note);
    auto *a = new SelectArg{static_cast<ChoiceKind>(kind), opts, defaultIndex < opts.size() ? defaultIndex : 0, name};
    entry->SetArg(a);
    SetEntrySuffix(entry, a->opts[a->sel].first);
    return entry;
}

MenuEntry *MakeGameSpeedEntry() {
    return AsGearCheck(MakeSelectEntry("ゲームスピード", 0, {{"×1.0", FloatBits(1.0f)}, {"×2.0", FloatBits(2.0f)}, {"×3.0", FloatBits(3.0f)},
                                                 {"×5.0", FloatBits(5.0f)}, {"×10.0", FloatBits(10.0f)}}, 1, ""));
}
MenuEntry *MakeFpsEntry() {
    // app+0x625 = 何フレームに 1 回描くか（1〜6。ゲームの設定関数 0x24164C も 6 = 10FPS まで）
    return AsGearCheck(MakeSelectEntry("FPS変更", 1, {{"10FPS", 0x601}, {"30FPS（通常）", 0x201}, {"60FPS", 0x101}}, 2, ""));
}
MenuEntry *MakeMoneyEntry() {
    return MakeSelectEntry("ギラン固定", 2, {{"99999999", 99999999}, {"表示しない（FFFFFFFF）", 0xFFFFFFFF}}, 0, "値は歯車から");
}
MenuEntry *MakeItemCountEntry() {
    return MakeSelectEntry("全アイテム数", 3, {{"1個", 1}, {"99個", 99}, {"255個", 255}, {"999個", 999}}, 1, "値は歯車から");
}
MenuEntry *MakeMaterialCountEntry() {
    return MakeSelectEntry("全素材数", 4, {{"1個", 1}, {"99個", 99}, {"255個", 255}, {"999個", 999}}, 1, "値は歯車から");
}
MenuEntry *MakeFairyponEntry() {
    return MakeSelectEntry("フェアリポンの行き先", 5, {{"お宝報酬画面", 0xA9B}, {"ジャラタッチ", 0x834}, {"ジャラ変更", 0x7FE},
                                                      {"自販機（購入不可）", 0x86A}}, 0, "");
}

// ---------------------------------------------------------------------------
// ボス技・ボススナック保存（設定フォルダ、最初から ON）
// ボス技: ロード時のジャラ検査 0x51F578 は 0x51956C で「ワザ / ブレイクがそのジャラ種類の技表にあるか」を調べ、
// 無い方を振り直して obj+0x1C / +0x20 に書く。書き込みは止めず、検査の結果だけ「表にある」にする:
// 0x5196BC and fp,fp,sl (E00BB00A) -> mov sl,#1 (E3A0A001)。0x51956C の呼び出し元は 0x51F5E4 / 0x51F630 だけ。
// ボススナック: 0x449658 は「おとも / ポケット等の枠から、条件を満たさないものを外す」処理（0x44A644(obj, handle, 0) が
// obj+0x08..0x1F / +0x20..0x7F の枠からハンドルを消す）。1 本目のループはカテゴリ 0（装備・服）、2 本目がスナック（カテゴリ 6）。
// 2 本目では fp = 0x3DD1E0(種類ID, カテゴリ)（CHARA_PARAM +0x38 下位 4bit != 0）、s = 0x3DBD3C(種類ID)、f = 0x3F1360(s) を見て
//   fp && f → 残す / fp == 0 → 外す / fp && !f && s != 0 → 外す / それ以外 → 残す。ボス（+0x38 が 0）は fp == 0 で外れていた。
// v1.0.50 は 0x449758 / 0x449D58 を mov r0,#0（fp = 0）にしていて、これは「全部外す」側だった（服と全スナックが外れた）。
// 正: スナックのループだけ、fp = 1、s = 0 にする → 必ず「残す」。服のループ（0x449758）は触らない。
//   0x449D58 bl 0x3DD1E0 -> mov r0,#1 (E3A00001)、0x449D7C bl 0x3DBD3C -> mov r0,#0 (E3A00000)
// ---------------------------------------------------------------------------
static CodePatch sBossWazaKeep(0x005196BC, {0xE3A0A001});
static CodePatch sBossSnackKeep1(0x00449D58, {0xE3A00001});
static CodePatch sBossSnackKeep2(0x00449D7C, {0xE3A00000});
static PatchSet  sBossKeepSet{&sBossWazaKeep, &sBossSnackKeep1, &sBossSnackKeep2};
static bool      sBossKeepOn = false;
static MenuEntry *sBossKeepEntry = nullptr;
// ⚙️ だけのエントリ（実行ループに入らない）。CTRPF の「前回 ON のエントリ」保存（CTRPFData.bin）にも載らない。
// 起動時に 1 回だけ BossKeepInit で当てる（既定 ON）。A で ON / OFF を切り替え、その場で当てる / 戻す。
static void BossKeepApply(bool on) {
    if (!IsSupportedBuild()) return;
    if (on && !sBossKeepOn) { sBossKeepSet.Acquire(); sBossKeepOn = true; }
    else if (!on && sBossKeepOn) { sBossKeepSet.Release(); sBossKeepOn = false; }
}
void BossKeepInit(MenuEntry *entry) {
    sBossKeepEntry = entry;
    BossKeepApply(true);
    SetEntrySuffix(entry, sBossKeepOn ? "ON" : "OFF");
}
// スナック入手でボスを渡す時に ON にする
bool EnsureBossKeep() {
    if (!sBossKeepOn) {
        BossKeepApply(true);
        if (sBossKeepEntry != nullptr) SetEntrySuffix(sBossKeepEntry, sBossKeepOn ? "ON" : "OFF");
    }
    return sBossKeepOn;
}
void BossKeep(MenuEntry *entry) {
    BossKeepApply(!sBossKeepOn);
    SetEntrySuffix(entry, sBossKeepOn ? "ON" : "OFF");
}

// ---------------------------------------------------------------------------
// まだ作っていないコード（押すと「未実装」と出して OFF に戻る）
// ---------------------------------------------------------------------------
static void PlaceholderFunc(MenuEntry *e) {
    if (!e->IsActivated())
        return;
    e->Disable();
    MessageBox(e->Name(), "まだ作っていません（解析中）")();
}

MenuEntry *MakePlaceholder(const std::string &name, const std::string &note) {
    return new MenuEntry(name, PlaceholderFunc, note.empty() ? "未実装（解析中）" : note);
}
} // namespace SW
