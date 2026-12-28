// シャッターチャンス確定 / ボス妖怪もシャッターチャンス / シャッターチャンス即成功
//
// 仕組み（静的解析。詳しくは docs の「シャッターチャンス確定」）
//  - 敵が出た時 0x4319F0: 0x6DDDA8 が OK なら 記録+0x63C = crc32("obtain_chara_%d" % 記録+2)（キー）。
//    種類表 battle+0x98F88（0x24 × 8）に登録し、スクリプト ShutterChanceLoadExtObj を呼ぶ。
//    同時に 3 体まで・同じ種類は 1 体だけ・鍵持ち（記録+0x950 bit0）は対象外。
//    0x6DDE10 の最後で CHARA の値 [+0x26]&0x3FF を見る: 0 なら対象外（ボス）、倒した数がそれより少なければ対象外。
//  - 倒した時 0x42C4BC（キーがある敵だけ）: 種類表を更新して ShutterChanceCreateExtObj を呼ぶ。候補はこのスクリプトが作る。
//  - 候補の +0x19 bit0 が立つと 0x4CB144 がイベントを作り、0x60FC84 が battle+0x990AC = キー、
//    状態1 が状態2（シャッターチャンス）へ切り替える。入る時 0x530BEC はキーで種類表と候補を引き、
//    ランク行 0x6F0EB8 が見つからないと中止（コード 8）。
#include "Cheats.hpp"
#include "Patch.hpp"
#include "Game.hpp"

namespace SW {

namespace {

template <typename T> inline T &At(u32 a) { return *reinterpret_cast<T *>(a); }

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

// 即成功の、成功の演出が終わらない時の打ち切り（毎フレーム数える）
u32 sEndWait = 0;
constexpr u32 kEndLimit = 180;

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

// 飛び先だけの中継（ldr pc,[pc,#-4]）。OFF でも残す
u32 Relay(u32 function) {
    const u32  cave  = AllocHookCave(8);
    CodePatch *patch = new CodePatch(cave, {0xE51FF004, function});
    return patch->Apply() ? cave : 0;
}

} // namespace

extern "C" {
// 始まりの 3・2・1 の終わり待ち 0x531600（bl 0x6AE708）の代わり。画面のスクリプトが動き出していたら待たない
s32 sw_shutter_ready(u32 screen, u32 index) {
    sEndWait = 0;
    if (At<u16>(screen + 0x48) > index && At<u32>(screen + 0x18) != 0)
        return 1;
    return reinterpret_cast<s32 (*)(u32, u32)>(0x006AE708)(screen, index);
}

// 成功・時間切れの演出の終わり待ち 0x531D3C（bl 0x6AE708）の代わり。終わりの合図が来なくても止まらないようにする
s32 sw_shutter_done(u32 screen, u32 index) {
    const s32 done = reinterpret_cast<s32 (*)(u32, u32)>(0x006AE708)(screen, index);
    return done > 0 || ++sEndWait > kEndLimit ? 1 : 0;
}
}

void ShutterChanceSure(MenuEntry *entry) {
    static Patches p;
    if (p.set == nullptr) {
        if (!IsSupportedBuild())
            return;
        // 0x6DDDA8（敵が出た時に 1 回だけ呼ばれる「シャッターチャンスになるか」）の条件を外す。
        // 1 を返せば、モデルの読み込みから倒した後の作成まで、ゲームが自分でやる
        p.set = new PatchSet{
            new CodePatch(0x006DDDE8, {0xE3500008}),                        // 同時に 3 体まで → 表の大きさの 8 体まで
            new CodePatch(0x006DDE84, {MakeB(0x006DDE84, 0x006DDED0)}),     // 同じ種類は 1 体だけ → 何体でも
            new CodePatch(0x006DDF00, {0xE1510001}),                        // cmp r1,r1: 倒した数の条件を無くす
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

// シャッターチャンス中の毎フレーム 0x531258。[+0xE] = 0 画面を探す、1 3・2・1 の終わり待ち、2 撮影中、3 成功、4 時間切れ
void ShutterChanceInstant(MenuEntry *entry) {
    static Patches p;
    if (p.set == nullptr) {
        if (!IsSupportedBuild())
            return;
        const u32 ready = Relay(reinterpret_cast<u32>(&sw_shutter_ready));
        const u32 done  = Relay(reinterpret_cast<u32>(&sw_shutter_done));
        p.set = new PatchSet{
            new CodePatch(0x0053163C, {MakeB(0x0053163C, 0x00531AF0)}), // 3・2・1 の後（元: 次のフレームへ）→ 成功
            new CodePatch(0x00531D3C, {MakeBL(0x00531D3C, done)}),
            new CodePatch(0x00531600, {MakeBL(0x00531600, ready)}),
            // 撮影中に ON にした時: 自動で撮って必ず成功
            new CodePatch(0x00531A3C, {0xE1A00000}),
            new CodePatch(0x00531AEC, {0xE1A00000}),
        };
    }
    Toggle(entry, p);
}

} // namespace SW
