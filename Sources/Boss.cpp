// ボス座標移動・ボス即死亡
// 戦闘の毎フレーム（0x4E1CE0 の bl 0x4A5AC4）→ 中継 0x792EEC〜0x792EF3 → BossFrame。一度入れたら外さない（何も頼まれていなければ素通り）
#include "Cheats.hpp"
#include "Game.hpp"

namespace SW {
using namespace CTRPluginFramework;
namespace {
constexpr u32 kSite = 0x004E1CE0, kSiteOrig = 0xEBFF0F77, kRelay = 0x00792EEC;
constexpr int kActors = 42;
constexpr float kStep = 12.0f;                  // 1 フレームに動かす量

volatile float sMoveX = 0, sMoveZ = 0;          // -1〜1。右、奥（画面の向き）
volatile int   sKill = 0;                       // 残りフレーム
volatile int   sKillResult = 0;                 // 1 = 倒した、2 = 相手がいない、3 = 倒せなかった
int  sMoveTarget = -1, sKillTarget = -1;        // ボスの印が無いときの相手
volatile bool sKillNew = false;
bool sKillBoss = false;

template <typename T> inline T &At(u32 a) { return *reinterpret_cast<T *>(a); }
inline u32 Record(u32 battle, int i) { return battle + 0x18160 + i * 0xA70; }

// 生きている敵なら、そのキャラ。違えば 0
u32 Enemy(u32 battle, u32 me, int i) {
    const u32 rec = Record(battle, i);
    if (At<s16>(rec) != i || At<u8>(rec + 0x617) != 0 || At<u8>(rec + 0x619) != 0)
        return 0;
    if (reinterpret_cast<u32 (*)(u32, s32, s32)>(0x004EB9B4)(2, At<s16>(me), i) == 0)
        return 0;
    const u32 chara = reinterpret_cast<u32 (*)(u32, u32)>(Addr::FnGetChara)(battle + 0x35050, rec + 8);
    return chara != 0 && At<s32>(chara + 0x196C) > 0 ? chara : 0;
}

// CHARA_PARAM のボスの印
bool IsBoss(u32 chara) { return reinterpret_cast<u32 (*)(u32)>(0x004655E4)(At<u32>(chara + 0x28)) != 0; }

// ボスがいれば true。いなければ target を最大HPが一番大きい敵にする（いなければ -1）
bool Search(u32 battle, u32 me, int &target) {
    s32 best = 0;
    target = -1;
    for (int i = 0; i < kActors; i++) {
        const u32 chara = Enemy(battle, me, i);
        if (chara == 0)
            continue;
        if (IsBoss(chara))
            return true;
        if (At<s32>(chara + 0x4C) > best) {
            best = At<s32>(chara + 0x4C);
            target = i;
        }
    }
    return false;
}

void Move(u32 battle, u32 me) {
    const float x = sMoveX, z = sMoveZ;
    if (x == 0 && z == 0) {
        sMoveTarget = -1;
        return;
    }
    const u32 input = At<u32>(0x00804CC8), map = At<u32>(0x00804CB8);
    if (input == 0 || map == 0)
        return;
    int found = -1;
    const bool boss = Search(battle, me, found);
    if (boss)
        sMoveTarget = -1;
    else if (sMoveTarget < 0 || Enemy(battle, me, sMoveTarget) == 0)
        sMoveTarget = found;
    const float rx = At<float>(input + 0x18), rz = At<float>(input + 0x20);   // 画面の右。奥 = (rz, -rx)
    for (int i = 0; i < kActors; i++) {
        const u32 chara = Enemy(battle, me, i);
        if (chara == 0 || !(boss ? IsBoss(chara) : i == sMoveTarget))
            continue;
        const u32 obj = reinterpret_cast<u32 (*)(u32, u32)>(0x0065E588)(map, Record(battle, i) + 0x28);
        if (obj == 0 || At<u32>(obj + 4) == 0)
            continue;
        At<float>(obj + 0x1C) += (rx * x + rz * z) * kStep;
        At<float>(obj + 0x24) += (rz * x - rx * z) * kStep;
        At<u8>(obj + 0x13C) |= 2;               // 「ここに置いた」印
    }
}

void Hit(u32 battle, u32 me, int i) {
    // 伏魔御廚子が控えた「自分が当てた技」。まだなら剣の1段目（Shrine.s の swing と同じ）
    static u32 strength[13] = {0, 0, 0, 0, 0x3F800000};
    u32 action = At<u32>(Addr::ShrineState + 0xBC);
    const u32 *power = &At<u32>(Addr::ShrineState + 0xC0);
    if (action == 0) {
        action = At<u32>(0x00808084);
        power = strength;
    }
    const u32 target[2] = {0x100, static_cast<u32>(i)};
    using DamageFn = void (*)(u32, u32, s32, const u32 *, u32, const u32 *, u32, u32, u32, u32, float);
    reinterpret_cast<DamageFn>(0x004D64D4)(battle, 0x4D5A5645, At<s16>(me), target, action, power, 6, 0, 0, 0, 1.0f);
}

void Kill(u32 battle, u32 me) {
    if (sKill <= 0)
        return;
    if (sKillNew) {
        sKillNew = false;
        sKillBoss = Search(battle, me, sKillTarget);
        if (!sKillBoss && sKillTarget < 0) {
            sKill = 0;
            sKillResult = 2;
            return;
        }
    }
    const int left = sKill - 1;
    bool alive = false;
    for (int i = 0; i < kActors; i++) {
        const u32 chara = Enemy(battle, me, i);
        if (chara == 0 || !(sKillBoss ? IsBoss(chara) : i == sKillTarget))
            continue;
        alive = true;
        if (left % 6 == 0)
            Hit(battle, me, i);
    }
    if (!alive)
        sKillResult = 1;
    else if (left == 0)
        sKillResult = 3;
    sKill = alive ? left : 0;
}

void BossFrame(u32 battle) {
    reinterpret_cast<void (*)(u32)>(0x004A5AC4)(battle);
    if (sKill <= 0 && sMoveX == 0 && sMoveZ == 0)
        return;
    const u32 me = reinterpret_cast<u32 (*)(u32)>(0x004CA258)(battle);
    if (me == 0)
        return;
    Move(battle, me);
    Kill(battle, me);
}

bool Install(void) {
    static bool done = false;
    if (done)
        return true;
    u32 v = 0;
    if (!Process::Read32(kSite, v) || v != kSiteOrig)
        return false;
    u32 relay[2] = {0xE51FF004, reinterpret_cast<u32>(&BossFrame)};
    if (!Process::Patch(kRelay, relay, sizeof(relay)))
        return false;
    done = Process::Patch(kSite, 0xEB000000 | (((kRelay - kSite - 8) >> 2) & 0xFFFFFF));
    return done;
}
} // namespace

// キーを空にした物は、押していない扱い
static bool Held(Hotkey &key) { return key.GetKeys() != 0 && key.IsDown(); }

// Hotkeys: [0] 奥、[1] 手前、[2] 左、[3] 右
void BossMove(MenuEntry *entry) {
    float x = 0, z = 0;
    if (IsSupportedBuild() && entry->IsActivated() && Install()) {
        if (Held(entry->Hotkeys[3])) x += 1;
        if (Held(entry->Hotkeys[2]))  x -= 1;
        if (Held(entry->Hotkeys[0]))    z += 1;
        if (Held(entry->Hotkeys[1]))  z -= 1;
    }
    sMoveX = x;
    sMoveZ = z;
}

// 歯車から実行。倒すのはメニューを閉じた後の戦闘のフレーム（BossFrame）、結果を出すのは BossKillTick
static bool sKillRunning = false;

void BossKill(MenuEntry *entry) {
    if (sKillRunning) {
        sKill = 0;
        sKillRunning = false;
        MessageBox("ボス即死亡を中止しました")();
        return;
    }
    if (!IsSupportedBuild() || GetBattleManager() == 0 || !InstallShrine() || !Install()) {
        MessageBox("戦闘中に使ってください")();
        return;
    }
    sKillResult = 0;
    sKillNew = true;
    sKill = 600;
    sKillRunning = true;
    MessageBox("メニューを閉じると倒します")();
}

void BossKillTick(void) {
    if (!sKillRunning || (sKillResult == 0 && GetBattleManager() != 0))
        return;
    static const char *const kText[] = {"Boss kill: battle ended", "Boss kill: done", "Boss kill: no enemy",
                                        "Boss kill: failed"};   // OSD は日本語が化けるので英字
    OSD::Notify(kText[sKillResult]);
    sKill = 0;
    sKillRunning = false;
}
} // namespace SW
