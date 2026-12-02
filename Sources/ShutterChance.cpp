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
// ボス: シャッターチャンスを始めるのは battle+0x990AC = キー（0x60FDC4）。状態1 がそれを見て状態2 に切り替える。
// ボスには出た時の登録（キー・候補・写真用モデル）が無いので、倒した時に直接始める:
//  1. 倒した時 0x42C860（元 ldr r0,[r4,#0x63C]）: キーのないボス（記録+4 & 0x10、実機: 黒竜ダークファルク = 0x10）なら
//     キー = crc("obtain_chara_%d" % 記録+2) を作り、種類表に 0x5D4804 で足して（状態2の入口 0x6EF4F0 が引く）、
//     0x60FC84 と同じ条件（battle+0x999C1 == 0、battle+0x975E4 == 0）なら battle+0x990AC = キー。
//     記録+0x63C には書かない（倒した時の写真用ポーズ作り＝読み込んでいないモデルを使う処理には入れない）
//  2. 状態2の入口 0x530DB0（bl 0x6EEE54 = 候補のモデル）: 候補が無ければボス自身のモデル（記録+0x2C、
//     倒した時の処理 0x42CA90 もこれで 0x6FB138 を引く）を返す
//  3. ランク行が無ければ先頭の行（0x6F0F10）
// ---------------------------------------------------------------------------
constexpr u32 kBossDefeatSite = 0x0042C860;
constexpr u32 kBossModelSite  = 0x00530DB0;

using Fn2   = u32 (*)(u32, u32);
using Fn3   = u32 (*)(u32, u32, u32);
using FnStr = u32 (*)(const char *);

bool sBossOn  = false;
u32  sBossKey = 0;
u32  sBossRec = 0;

extern "C" u32 ShutterBossDefeat(u32 rec) {
    const u32 key = *(u32 *)(rec + 0x63C);
    if (key != 0 || !sBossOn || (*(u32 *)(rec + 4) & 0x10) == 0)
        return key;
    const u32 battle = GetBattleManager();
    if (battle == 0)
        return key;
    const u32 chara = reinterpret_cast<Fn2>(Addr::FnGetChara)(battle + 0x35050, rec + 8);
    if (chara == 0)
        return key;
    char name[32];
    snprintf(name, sizeof(name), "obtain_chara_%d", (int)*(u16 *)(rec + 2));
    const u32 k = reinterpret_cast<FnStr>(0x0013574C)(name);
    reinterpret_cast<Fn3>(0x005D4804)(battle + 0x98F68, k, *(u32 *)(chara + 0x28));
    if (*(u8 *)(battle + 0x999C1) == 0 && *(u8 *)(battle + 0x975E4) == 0) {
        sBossKey = k;
        sBossRec = rec;
        *(u32 *)(battle + 0x990AC) = k;
    }
    return key;   // 0 のまま（写真用ポーズ作りには入れない）
}

extern "C" u32 ShutterBossModel(u32 list, u32 *keyPtr) {
    const u32 r = reinterpret_cast<Fn2>(0x006EEE54)(list, (u32)keyPtr);
    if (r == 0 && sBossOn && sBossKey != 0 && *keyPtr == sBossKey)
        return *(u32 *)(sBossRec + 0x2C);
    return r;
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
        // 倒した時: BL ケーブ → d0-d7 も保存して ShutterBossDefeat(r4) の戻り値を r0 に
        const u32 cave1 = AllocHookCave(12 * 4);
        static u32 c1[12];
        c1[0]  = 0xE92D50EE;   // push  {r1-r3,r5-r7,r12,lr}
        c1[1]  = 0xED2D0B10;   // vpush {d0-d7}
        c1[2]  = 0xE1A00004;   // mov   r0,r4
        c1[3]  = 0xE59FC00C;   // ldr   r12,=ShutterBossDefeat
        c1[4]  = 0xE12FFF3C;   // blx   r12
        c1[5]  = 0xECBD0B10;   // vpop  {d0-d7}
        c1[6]  = 0xE8BD50EE;   // pop   {r1-r3,r5-r7,r12,lr}
        c1[7]  = 0xE12FFF1E;   // bx    lr
        c1[8]  = (u32)&ShutterBossDefeat;
        c1[9]  = 0; c1[10] = 0; c1[11] = 0;
        // 状態2の入口: bl 0x6EEE54 → ケーブ → ShutterBossModel(r0, r1)（lr はそのまま）
        const u32 cave2 = AllocHookCave(2 * 4);
        static u32 c2[2];
        c2[0] = 0xE51FF004;   // ldr pc,[pc,#-4]
        c2[1] = (u32)&ShutterBossModel;
        p.set = new PatchSet{
            new CodePatch(cave1, c1, 12),
            new CodePatch(cave2, c2, 2),
            new CodePatch(kBossDefeatSite, {MakeBL(kBossDefeatSite, cave1)}),
            new CodePatch(kBossModelSite, {MakeBL(kBossModelSite, cave2)}),
            // 0x6F0F10 mov r0,#0（ランク行なし）→ ldr r0,[r3,#8]: 先頭の行を使う
            new CodePatch(0x006F0F10, {0xE5930008}),
        };
    }
    sBossOn = entry->IsActivated() && IsSupportedBuild();
    if (!sBossOn) sBossKey = 0;
    Toggle(entry, p);
}

} // namespace SW
