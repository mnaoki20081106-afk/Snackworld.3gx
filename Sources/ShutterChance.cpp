// シャッターチャンス確定 / ボス妖怪もシャッターチャンス / シャッターチャンス即成功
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
// 入手: シャッターチャンス成功 0x531B34 で 0x3DEDE8(6, キャラ, …) がスナックを作り、
// battle+0x98860（最大 0x40、数は +0x98960）に足す（リザルト 0x541480 がここを読む）。
// 0x3DEDE8 の中の 0x3DEEFC → 0x3DD1E0(キャラ, 6) は CHARA_PARAM+0x38 の下 4 ビットが 0 なら 0（ボス）→ スナックなし。
// 0x3DD1E0 はほかの入手でも使うので、シャッターチャンスから呼んだ時だけ 1 にする:
//   0x531B34 bl 0x3DEDE8 → ケーブ1（印を立てて 0x3DEDE8、印を消す）
//   0x3DEEFC bl 0x3DD1E0 → ケーブ2（印があれば 1、なければ 0x3DD1E0）
// ---------------------------------------------------------------------------
constexpr u32 kShutterMakeSite  = 0x00531B34;
constexpr u32 kObtainCheckSite  = 0x003DEEFC;
constexpr u32 kMakeSnack        = 0x003DEDE8;
constexpr u32 kCanObtain        = 0x003DD1E0;
u32 sInShutterMake = 0;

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
    static u32 sCave1, sCave2;
    static u32 sC1[10], sC2[7];
    if (p.set == nullptr) {
        sCave1 = AllocHookCave(sizeof(sC1));
        sC1[0] = 0xE92D4010;                          // push {r4,lr}
        sC1[1] = 0xE59FC018;                          // ldr  r12,=&sInShutterMake
        sC1[2] = 0xE3A04001;                          // mov  r4,#1
        sC1[3] = 0xE58C4000;                          // str  r4,[r12]
        sC1[4] = MakeBL(sCave1 + 16, kMakeSnack);     // bl   0x3DEDE8
        sC1[5] = 0xE59FC008;                          // ldr  r12,=&sInShutterMake
        sC1[6] = 0xE3A04000;                          // mov  r4,#0
        sC1[7] = 0xE58C4000;                          // str  r4,[r12]
        sC1[8] = 0xE8BD8010;                          // pop  {r4,pc}
        sC1[9] = (u32)&sInShutterMake;
        sCave2 = AllocHookCave(sizeof(sC2));
        sC2[0] = 0xE59FC010;                          // ldr  r12,=&sInShutterMake
        sC2[1] = 0xE59CC000;                          // ldr  r12,[r12]
        sC2[2] = 0xE35C0000;                          // cmp  r12,#0
        sC2[3] = 0x13A00001;                          // movne r0,#1
        sC2[4] = 0x112FFF1E;                          // bxne lr
        sC2[5] = MakeB(sCave2 + 20, kCanObtain);      // b    0x3DD1E0
        sC2[6] = (u32)&sInShutterMake;
        p.set = new PatchSet{
            // 0x4EB360（0x6DDDA8 の最初で呼ぶ「このキャラはシャッターチャンスを出せるか」、呼び出し元はここだけ）:
            //   CHARA_PARAM+0x38 の下 4 ビットが 0 / 1 なら不可、CHARA の値 [+0x26]&0x3FF が 0 なら不可（ボス）
            //   → 下 4 ビットは 1 だけ不可にして、値の判定はやめて 1 を返す
            new CodePatch(0x004EB3D8, {0xE200000F,     // and  r0,r0,#0xF
                                       0xE3500001,     // cmp  r0,#1
                                       0x0A000007,     // beq  0x4EB404（0 を返す）
                                       0xE1A00000,     // nop
                                       0xE3A00001,     // mov  r0,#1
                                       0xE8BD8010}),   // pop  {r4,pc}
            // 0x6DDDD0 ands r0,r0,#0x60 → #0x70: 記録+4 の 0x10（ボス）も敵として通す
            // （実機 2026-12-02: 黒竜ダークファルクの記録+4 = 0x10、+0x950 = 0x10、種類表の数 = 0 → ここで対象外だった）
            new CodePatch(0x006DDDD0, {0xE2100070}),
            // 0x6DDEF8 beq（[+0x26]&0x3FF == 0 なら対象外）→ nop
            new CodePatch(0x006DDEF8, {0xE1A00000}),
            new CodePatch(sCave1, sC1, 10),
            new CodePatch(sCave2, sC2, 7),
            new CodePatch(kShutterMakeSite, {MakeBL(kShutterMakeSite, sCave1)}),
            new CodePatch(kObtainCheckSite, {MakeBL(kObtainCheckSite, sCave2)}),
            // 0x6F0F10 mov r0,#0（ランク行なし）→ ldr r0,[r3,#8]: 先頭の行を使う
            new CodePatch(0x006F0F10, {0xE5930008}),
        };
    }
    Toggle(entry, p);
}

// シャッターチャンス中の毎フレーム 0x531258。[+0xD] = 0 次のピントを決める、1 撮影待ち、2 撮った（次のフレームに
// ピント 0x6AE708(画面+0x180, 0xB) が 1 以上なら成功 0x531AF0、0 なら失敗 0x531C70）
void ShutterChanceInstant(MenuEntry *entry) {
    static Patches p;
    if (p.set == nullptr)
        p.set = new PatchSet{
            new CodePatch(0x00531A3C, {0xE1A00000}),   // beq（ボタンを押していない）→ nop: 始まったら自動で撮る
            new CodePatch(0x00531AEC, {0xE1A00000}),   // ble（ピントが合っていない）→ nop: 必ず成功
        };
    Toggle(entry, p);
}

} // namespace SW
