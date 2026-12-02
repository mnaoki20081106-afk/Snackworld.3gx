// シャッターチャンス確定 / ボス妖怪もシャッターチャンス
//
// 仕組み（静的解析 2026-12-02）
//  - 敵が出た時 0x4319F0: 0x6DDDA8 が OK なら 記録+0x63C = crc32("obtain_chara_%d" % 記録+2)（キー）。
//    種類表 battle+0x98F88（0x24 × 8）とシャッターチャンス候補 battle+0x963B0 にキーで登録される。
//    0x6DDE10 の最後で CHARA の値 [+0x26]&0x3FF を見る: 0 なら対象外（ボス）、進み具合より大きければ対象外。
//  - 倒した時 0x42C4BC（キーがある敵だけ）: 種類表を更新して ShutterChanceCreateExtObj を呼ぶ。
//  - 候補の +0x19 bit0 が立つと 0x4CB144 がイベントを作り、0x60FC84 が battle+0x990AC = キー、
//    状態1 が状態2（シャッターチャンス）へ切り替える。入る時 0x530BEC はキーで種類表と候補を引き、
//    ランク行 0x6F0EB8 が見つからないと中止（コード 8）。
#include "Cheats.hpp"
#include "Patch.hpp"
#include "Game.hpp"
#include <cstdio>

namespace SW {

namespace {

// 倒した時 0x42CD78（元: ldr r0,[sp,#0xA8]）から BL。候補に 0x5CB804(battle+0x963B0, &キー, 3) で印を付ける
const u32 kDefeatCave[] = {
    0xE92D506F, // push  {r0-r3,r5,r6,r12,lr}
    0xE59F0040, // ldr   r0,=0x804CA8
    0xE5900000, // ldr   r0,[r0]
    0xE3500000, // cmp   r0,#0
    0x15900000, // ldrne r0,[r0]
    0x13500000, // cmpne r0,#0
    0x0A000008, // beq   skip
    0xE2800A96, // add   r0,r0,#0x96000
    0xE2800E3B, // add   r0,r0,#0x3B0
    0xE2841C06, // add   r1,r4,#0x600
    0xE281103C, // add   r1,r1,#0x3C      ; &記録+0x63C
    0xE5912000, // ldr   r2,[r1]
    0xE3520000, // cmp   r2,#0
    0x13A02003, // movne r2,#3
    0x159FC010, // ldrne r12,=0x5CB804
    0x112FFF3C, // blxne r12
    0xE8BD506F, // skip: pop {r0-r3,r5,r6,r12,lr}
    0xE59D00A8, // ldr   r0,[sp,#0xA8]    ; 元の命令
    0xE12FFF1E, // bx    lr
    0x00804CA8,
    0x005CB804,
};
constexpr u32 kDefeatSite = 0x0042CD78;

// ---------------------------------------------------------------------------
// ボス: 最初からいるボスは敵を出す処理 0x4319F0 の「出た瞬間」（[データ]&4）を通らないので、キーが付かない
// （実機 2026-12-02: 聖王デミグラス戦で 0x4335C4 に来たのはお供（種類 2）だけ）。
// そこで毎フレームのバトル更新 0x53729C（bl 0x4CAF34、r0 = battle）からプラグインの関数を呼び、
// キーのない記録に 0x433690〜0x43378C と同じ登録をする:
//   0x6DDDA8 で対象か → キー = crc("obtain_chara_%d" % 記録+2) → 記録+0x63C、0x5D4804 で種類表、
//   ShutterChanceLoadExtObj(名前, キー) を 0x4E4D74 で呼ぶ
// ---------------------------------------------------------------------------
constexpr u32 kTickSite = 0x0053729C;
constexpr u32 kTickFunc = 0x004CAF34;

using Fn2      = u32 (*)(u32, u32);
using Fn3      = u32 (*)(u32, u32, u32);
using FnStr    = u32 (*)(const char *);
using FnVal    = void (*)(void *, u32);
using FnScript = u32 (*)(u32, u32, u32, void **, u32);
using FnDtor   = void (*)(void *, u32, u32, u32);

bool sBossOn = false;
u64  sTried  = 0;   // 記録ごとに 1 回だけ調べる（記録が空になったら消す）

void RegisterBoss(u32 battle, u32 rec) {
    const u32 kindMgr = battle + 0x98F68;
    if (reinterpret_cast<Fn2>(0x006DDDA8)(kindMgr, rec) == 0)
        return;
    const u32 chara = reinterpret_cast<Fn2>(Addr::FnGetChara)(battle + 0x35050, rec + 8);
    if (chara == 0)
        return;
    char name[32];
    snprintf(name, sizeof(name), "obtain_chara_%d", (int)*(u16 *)(rec + 2));
    const u32 key = reinterpret_cast<FnStr>(0x0013574C)(name);
    *(u32 *)(rec + 0x63C) = key;
    reinterpret_cast<Fn3>(0x005D4804)(kindMgr, key, *(u32 *)(chara + 0x28));
    u32 res = *(u32 *)(chara + 0x20);
    if ((*(u8 *)(rec + 0x681) & 0x20) && *(u32 *)(rec + 0x694) != 0)
        res = 0x71842605;
    alignas(8) u8 vals[16];
    reinterpret_cast<FnVal>(0x006A5BD4)(vals, res);
    reinterpret_cast<FnVal>(0x006A5BD4)(vals + 8, key);
    void *argv[2] = {vals, vals + 8};
    reinterpret_cast<FnScript>(0x004E4D74)(battle, 0, 0x7BDCD904, argv, 2);   // ShutterChanceLoadExtObj
    reinterpret_cast<FnDtor>(0x00100294)(vals, 0x002443D8, 8, 2);
}

extern "C" void ShutterBossTick(u32 battle) {
    if (!sBossOn || battle == 0)
        return;
    const u32 player = GetPlayerRecord();
    for (u32 i = 0; i < 42; ++i) {
        const u32 rec = battle + 0x18160 + i * 0xA70;
        const u64 bit = 1ull << i;
        if (*(s16 *)rec == -1) { sTried &= ~bit; continue; }
        if ((sTried & bit) || rec == player) continue;
        sTried |= bit;
        if (*(u32 *)(rec + 0x63C) == 0)
            RegisterBoss(battle, rec);
    }
}

struct Patches {
    PatchSet *set = nullptr;
    bool      on  = false;
};

void Toggle(MenuEntry *entry, Patches &p) {
    if (!IsSupportedBuild())
        return;
    if (entry->IsActivated()) {
        if (!p.on) {
            p.set->Acquire();
            p.on = true;
        }
    } else if (p.on) {
        p.set->Release();
        p.on = false;
    }
}

} // namespace

void ShutterChanceSure(MenuEntry *entry) {
    static Patches p;
    if (p.set == nullptr) {
        const u32 cave = AllocHookCave(sizeof(kDefeatCave));
        p.set = new PatchSet{
            new CodePatch(cave, kDefeatCave, sizeof(kDefeatCave) / 4),
            new CodePatch(kDefeatSite, {MakeBL(kDefeatSite, cave)}),
            // 0x6DDF00 cmp r1,r0 → cmp r1,r1: 進み具合の条件を無くす
            new CodePatch(0x006DDF00, {0xE1510001}),
        };
    }
    Toggle(entry, p);
}

void ShutterChanceBoss(MenuEntry *entry) {
    static Patches p;
    if (p.set == nullptr) {
        // 0x53729C bl 0x4CAF34 → ケーブ: ShutterBossTick(r0 = battle) を呼んでから 0x4CAF34 へ
        const u32 cave = AllocHookCave(6 * 4);
        static u32 tick[6];
        tick[0] = 0xE92D503F;                     // push {r0-r5,r12,lr}
        tick[1] = 0xE59FC008;                     // ldr  r12,=ShutterBossTick
        tick[2] = 0xE12FFF3C;                     // blx  r12
        tick[3] = 0xE8BD503F;                     // pop  {r0-r5,r12,lr}
        tick[4] = MakeB(cave + 16, kTickFunc);    // b    0x4CAF34
        tick[5] = (u32)&ShutterBossTick;
        p.set = new PatchSet{
            new CodePatch(cave, tick, 6),
            new CodePatch(kTickSite, {MakeBL(kTickSite, cave)}),
            // 0x6DDEF8 beq（[+0x26]&0x3FF == 0 なら対象外）→ nop
            new CodePatch(0x006DDEF8, {0xE1A00000}),
            // 0x6F0F10 mov r0,#0（ランク行なし）→ ldr r0,[r3,#8]: 先頭の行を使う
            new CodePatch(0x006F0F10, {0xE5930008}),
        };
    }
    sBossOn = entry->IsActivated() && IsSupportedBuild();
    if (!sBossOn) sTried = 0;
    Toggle(entry, p);
}

} // namespace SW
