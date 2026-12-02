// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボスの技枠をスナックに写す（テスト）
//
// 実機（2026-12-02、スカーギラン戦）で分かったこと:
//   - 敵のボスもおともも同じ AI で動く: 0x4A1170（キャラの AI 更新）→ 0x5B6F28（技を決める、AI 作業領域 +0x148）
//     → 0x5B5EBC（実行）→ 0x4E610C → 0x494754（行動パケット 種類5）→ … → 0x4E8150
//   - AI 作業領域（戦闘 + 0x8EE00 + 番号*0x218）はボスとスナックで同じデータ（+0x160）を指していて、違うのは
//     その場の状態だけ。何をするかは、キャラが持つ技の枠（キャラ +0x174 の管理、+0xD48 から 0x68 × 24 枠）で決まる
// このエントリ: 歯車で「写し元（ボス）」「写し先（スナック）」のキャラ番号を選び、写し先の技の枠 24 個を
// 写し元のものに置き換える（1 回だけ。メニューを開いている間はゲームが止まっている）。
// キャラ番号: 記録 = 戦闘 + 0x18160 + 番号*0xA70。実機では 0 = 自分、1 = スナック、2 = スカーギラン
// キャラ = 戦闘 + 0x35050 + [記録+0xC]*0x1998（0x58BDA8 と同じ計算。[キャラ+0x18D8]... は確かめずに [記録+0xC] < 0x2E だけ見る）
#include "Cheats.hpp"
#include "Game.hpp"
#include <cstring>

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kBattleRoot = 0x00804CA8;
constexpr u32 kRecBase    = 0x18160, kRecSize = 0xA70;
constexpr u32 kCharaBase  = 0x35050, kCharaSize = 0x1998;
constexpr u32 kSlots      = 0x174 + 0xD48, kSlotSize = 0x68, kSlotCount = 24;

u32 sFrom = 2, sTo = 1;

u32 Battle() {
    u32 p = 0, b = 0;
    if (!Process::Read32(kBattleRoot, p) || p == 0 || !Process::Read32(p, b)) return 0;
    return b;
}

// 0 なら居ない
u32 CharaOf(u32 battle, u32 idx) {
    if (idx >= 0x2A) return 0;
    const u32 rec = battle + kRecBase + idx * kRecSize;
    s16 no = -1;
    u32 ci = 0;
    if (!Process::Read16(rec, *reinterpret_cast<u16 *>(&no)) || no == -1) return 0;
    if (!Process::Read32(rec + 0xC, ci) || ci >= 0x2E) return 0;
    const u32 c = battle + kCharaBase + ci * kCharaSize;
    return Process::CheckAddress(c + kSlots + kSlotSize * kSlotCount - 1, MEMPERM_READ | MEMPERM_WRITE) ? c : 0;
}
} // namespace

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    Keyboard kb("", {"実行", Utils::Format("写し元（ボス）: %lu", (unsigned long)sFrom),
                     Utils::Format("写し先（スナック）: %lu", (unsigned long)sTo)});
    const int c = kb.Open();
    if (c == 1 || c == 2) {
        u32 v = c == 1 ? sFrom : sTo;
        if (Keyboard("キャラ番号（0〜41）").Open(v, v) >= 0 && v < 0x2A) (c == 1 ? sFrom : sTo) = v;
        return;
    }
    if (c != 0) return;
    const u32 battle = Battle();
    if (battle == 0) { MessageBox("戦闘中ではありません")(); return; }
    const u32 src = CharaOf(battle, sFrom), dst = CharaOf(battle, sTo);
    if (src == 0 || dst == 0 || src == dst) {
        MessageBox(Utils::Format("キャラが見つかりません（元 %lu → %08lX / 先 %lu → %08lX）",
                                 (unsigned long)sFrom, (unsigned long)src, (unsigned long)sTo, (unsigned long)dst))();
        return;
    }
    std::memcpy(reinterpret_cast<void *>(dst + kSlots), reinterpret_cast<const void *>(src + kSlots), kSlotSize * kSlotCount);
    MessageBox(Utils::Format("技の枠 24 個を写しました\n元 キャラ%lu %08lX → 先 キャラ%lu %08lX",
                             (unsigned long)sFrom, (unsigned long)src, (unsigned long)sTo, (unsigned long)dst))();
    (void)entry;
}

} // namespace SW
