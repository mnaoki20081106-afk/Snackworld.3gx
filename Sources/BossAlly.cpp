// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックをボスのAIで動かす
//
// 分かったこと（実機の BP と静的解析）:
//   - 敵のボスもおとももキャラの AI 更新 0x4A1170 → 技を決める 0x5B6F28 で動く。AI の設定は 0x565420 が選ぶ:
//     記録 +0x908（ボスのフェーズの AI 設定）→ ボス情報 +0 → 無ければおともの設定（0x5B6CB0）
//   - ボスのスナックは敵のボスと同じ CHARA_PARAM で作られる（snack.csv の param にボスの技が全部ある / 0x4655E4 がボス情報を返す）
//   - 敵のボスは出撃（0x496A54）の 0x4978A8 でフェーズ設定 0x4DAC28(戦闘, キャラ番号, 最初のフェーズ) を通る。これが
//     +0x908（AI 設定）/ +0x90D（フェーズ）/ +0x90E を入れ、0x5656A0 でそのフェーズの技を技の枠に入れる
//   - スナックは別の生成（0x49805C）で作られ、0x4DAC28 を通らない → +0x908 が 0 でボス情報 +0 も 0 → おともの設定
//     （v1.0.103 で AI 設定だけ渡したら、技の枠にボスの技が無くて止まった）
// ON の間、0x565420 の 0x56544C（ボス情報を引くところ。ゲームのスレッド）を差し替え、ボスのスナックで +0x908 が 0 なら
// 敵の出撃と同じ引数で 0x4DAC28 を 1 回呼ぶ。以降は +0x908 があるので、ゲームの元の流れでボスとして動く。
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" void sw_stub_boss_ai(void);
extern "C" void sw_stub_boss_slots(void);

namespace {

// data/jara/snack.csv の group ボス の param_id
constexpr u32 kBossSnackParams[] = {
    0x369B6538,   // メドゥーサ
    0x06A5CD18,   // クラーケン
    0xD4F84148,   // セイ
    0xA060A8C7,   // レーン
    0xFD7DD137,   // フェニックス
    0xA358450C,   // ゴルゴーン
    0xB7832A77,   // 凶悪ブタ子
    0x1D8B2102,   // デュラハン
    0x7044D84D,   // レイトーイカ
    0x6F0B607A,   // ヴァンパイア
    0xE2B11226,   // 朱雀
    0xCE596BC6,   // レドラ
    0x0FD7B406,   // ブルド
    0x9635D207,   // グリゴン
    0x10776BEC,   // 地獄のジョーカー
    0x1A71C7AD,   // 天狗王
    0x2A9C0591,   // ユウコ
    0x5E04EC1E,   // アツコ
    0x374669E3,   // ガーディアン
    0xA0FB2A66,   // 真魔獣ビネゲレス
    0x35CB1172,   // 白銀兵
    0xFF46BCD1,   // 魔王竜スカードン
    0x9853A7A7,   // マジンガーディアン
    0x59DD7867,   // ゲッターガーディアン
    0x518259C0,   // 闇魔獣ビネガロス
    0x260C9CEB,   // ケルベロス
    0x88CCB028,   // ゾンビキング
    0x334FF11C,   // 聖竜デアファルコン
    0x4E4BC734,   // 死霊王ネクロード
    0xEA15C6FD,   // オルトロス
    0xC71FBC4F,   // 神祖竜スカーギラン
    0x5D5F20B1,   // ファイアードラゴン
    0xCAEE11E9,   // 黒竜ダークファルク
    0x7AB73123,   // ギリメカラ
    0x9448FEF4,   // 魔王デミグラス
    0x90841090,   // マシンドレイク
    0xEBB184BA,   // 聖王デミグラス
    0x054E4B6D,   // 象魔神タイラント
};

volatile bool g_bossAllyOn = false;

using FnBossInfo = u32 (*)(u32 paramId);                    // 0x4655E4
using FnBossCfg  = u32 (*)(u32 mgr, u32 id, u32 zero);     // 0x6EC7D8
using FnSetPhase = void (*)(u32 battle, s32 idx, u32 phase); // 0x4DAC28

inline u32 R32(u32 a) { return *reinterpret_cast<volatile u32 *>(a); }
inline u16 R16(u32 a) { return *reinterpret_cast<volatile u16 *>(a); }
inline u8  R8(u32 a)  { return *reinterpret_cast<volatile u8 *>(a); }

bool IsBossSnackParam(u32 id) {
    for (u32 x : kBossSnackParams)
        if (x == id) return true;
    return false;
}

// 出撃の 0x497860〜0x4978A8 と同じ: [[戦闘+0x999FC]+0x10] → 0x6EC7D8(…, ボス ID, 0) → フェーズの表の先頭 +0xA
bool FirstPhase(u32 battle, u32 info, u32 &phase) {
    const u32 m = R32(battle + 0x999FC);
    if (m == 0) return false;
    const u32 cfgMgr = R32(m + 0x10);
    if (cfgMgr == 0) return false;
    const u32 cfg = reinterpret_cast<FnBossCfg>(0x006EC7D8)(cfgMgr, R32(info + 4), 0);
    if (cfg == 0 || R16(cfg + 8) == 0) return false;
    const u32 list = R32(cfg + 4);
    if (list == 0) return false;
    phase = R8(list + 0xA);
    return true;
}

} // namespace

// 記録 +4 を敵のボスと同じ 0x10 に書き換えたボスのスナック（OFF / 戦闘が変わったら戻す・忘れる）
struct Conv { u32 rec; u8 orig; };
Conv g_conv[8];
u32 g_convCount = 0;
u32 g_convBattle = 0;
bool IsConverted(u32 rec) {
    for (u32 i = 0; i < g_convCount; ++i)
        if (g_conv[i].rec == rec) return true;
    return false;
}

volatile u32 g_dbgParam = 0, g_dbgIdx = 0, g_dbgPhase = 0, g_dbgAi = 0, g_dbgSeq = 0;   // エントリが OSD に出す

// 0x56544C の代わり。r0 = [キャラ+0x28]（CHARA_PARAM id）、r1 = 記録（スタブが r4 を渡す）
extern "C" u32 sw_boss_ally_lookup(u32 paramId, u32 rec) {
    const u32 info = reinterpret_cast<FnBossInfo>(0x004655E4)(paramId);
    if (!g_bossAllyOn || info == 0 || rec == 0 || !IsBossSnackParam(paramId)) return info;
    if ((R8(rec + 4) & 3) == 0 && !IsConverted(rec)) return info;   // 敵側（本物のボス）は触らない。param は敵のボスと同じ
    if (R32(rec + 0x908) != 0 || R32(info) != 0) return info;   // もうフェーズがある / ボス情報に AI 設定がある
    u32 p = R32(0x00804CA8);
    const u32 battle = p != 0 ? R32(p) : 0;
    u32 phase = 0;
    if (battle == 0 || !FirstPhase(battle, info, phase)) return info;
    const s16 idx = static_cast<s16>(R16(rec));
    if (idx < 0 || idx >= 0x2A) return info;
    // 実機（v1.0.106）: スナックの記録 +4 = 01、敵のボスは 10。フェーズ設定の中の 0x5656A0（技の枠に AI 設定の技の
    // カテゴリを割り当てる）は +4 & 0x10（か +0x18）が無いと、枠を順に並べるだけになり、ボスの AI の
    // 「カテゴリ N の技を使え」（D34ADF66）が見つからない。呼ぶ間だけ 0x10 を立てて、戻す
    volatile u8 *flags = reinterpret_cast<volatile u8 *>(rec + 4);
    const u8 saved = *flags;
    *flags = saved | 0x10;
    reinterpret_cast<FnSetPhase>(0x004DAC28)(battle, idx, phase);   // 敵の出撃と同じフェーズ設定
    *flags = saved;
    g_dbgParam = paramId; g_dbgIdx = static_cast<u32>(idx); g_dbgPhase = phase; g_dbgAi = R32(rec + 0x908); ++g_dbgSeq;
    return info;   // 今回はボス情報 +0（0）のまま。次から +0x908 で元の流れ
}

// 0x506968 の代わり（sw_stub_boss_slots）。ctx +0xC = 記録、+0x10 = キャラ。
// 実機（v1.0.105）: ボスのスナックは関門を通って評価 0x506878 まで来るが、味方側は技の枠を 4 個しか見ないので 0 が返る
// （BP 0x504FD0、lr 0x50699C）。ボスのスナックで、フェーズが入っていれば全部（24 個）見る
extern "C" u32 sw_boss_all_slots(u32 ctx) {
    if (!g_bossAllyOn || ctx == 0) return 0;
    const u32 rec = R32(ctx + 0xC), chara = R32(ctx + 0x10);
    if (rec == 0 || chara == 0 || (R8(rec + 4) & 3) == 0) return 0;   // 味方側だけ
    return IsBossSnackParam(R32(chara + 0x28)) && R32(rec + 0x908) != 0 ? 1 : 0;
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kSite = 0x0056544C;
constexpr u32 kOrig0 = 0xEBFC0064, kOrig1 = 0xE3500000;   // bl 0x4655E4 / cmp r0,#0
constexpr u32 kSite2 = 0x00506968;
constexpr u32 kOrig2a = 0xE3100003, kOrig2b = 0x13A08004; // tst r0,#3 / movne r8,#4
CodePatch *sHook = nullptr, *sHook2 = nullptr;
}

namespace {
constexpr u32 kRecBase = 0x18160, kRecSize = 0xA70, kCharaBase = 0x35050, kCharaSize = 0x1998;

u32 CurrentBattle() {
    const u32 p = R32(0x00804CA8);
    return p != 0 ? R32(p) : 0;
}

void RestoreConverted() {
    if (g_convBattle != 0 && g_convBattle == CurrentBattle())
        for (u32 i = 0; i < g_convCount; ++i)
            if (static_cast<s16>(R16(g_conv[i].rec)) != -1)
                *reinterpret_cast<volatile u8 *>(g_conv[i].rec + 4) = g_conv[i].orig;
    g_convCount = 0;
    g_convBattle = 0;
}

// 味方側のボスのスナックの記録 +4 を、敵のボスと同じ 0x10 にする（キャラの AI 更新 0x4A1170 の中の
// 「敵か味方か」の分かれ道を全部敵のボスの道にする）。実機: スナック 01 / 敵スカーギラン 10
void ConvertBossSnacks() {
    const u32 battle = CurrentBattle();
    if (battle != g_convBattle) { g_convCount = 0; g_convBattle = battle; }
    if (battle == 0) return;
    for (u32 i = 0; i < 0x2A && g_convCount < 8; ++i) {
        const u32 rec = battle + kRecBase + i * kRecSize;
        if (static_cast<s16>(R16(rec)) == -1 || IsConverted(rec)) continue;
        const u8 flags = R8(rec + 4);
        if ((flags & 3) == 0) continue;                       // 味方側だけ
        const u32 ci = R32(rec + 0xC);
        if (ci >= 0x2E) continue;
        const u32 chara = battle + kCharaBase + ci * kCharaSize;
        if (!IsBossSnackParam(R32(chara + 0x28))) continue;
        g_conv[g_convCount++] = Conv{rec, flags};
        *reinterpret_cast<volatile u8 *>(rec + 4) = 0x10;
        OSD::Notify(Utils::Format("BossAI: chara %lu  %02X -> 10", (unsigned long)i, (unsigned)flags));
    }
}
} // namespace

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (sHook == nullptr)
        sHook = new CodePatch(kSite, {0xE51FF004, reinterpret_cast<u32>(&sw_stub_boss_ai)});   // ldr pc,[pc,#-4]
    if (sHook2 == nullptr)
        sHook2 = new CodePatch(kSite2, {0xE51FF004, reinterpret_cast<u32>(&sw_stub_boss_slots)});
    if (entry->IsActivated()) {
        if (!g_bossAllyOn) {
            u32 w0 = 0, w1 = 0;
            Process::Read32(kSite, w0);
            Process::Read32(kSite + 4, w1);
            u32 w2 = 0, w3 = 0;
            Process::Read32(kSite2, w2);
            Process::Read32(kSite2 + 4, w3);
            if (w0 != kOrig0 || w1 != kOrig1 || w2 != kOrig2a || w3 != kOrig2b) {
                OSD::Notify("BossAlly: hook site is not the expected code");
                entry->Disable();
                return;
            }
            g_bossAllyOn = true;
            sHook->Apply();
            sHook2->Apply();
        }
        ConvertBossSnacks();
        static u32 shown = 0;
        if (shown != g_dbgSeq) {
            shown = g_dbgSeq;
            OSD::Notify(Utils::Format("BossAI: chara %lu phase %lu AI %08lX", (unsigned long)g_dbgIdx,
                                      (unsigned long)g_dbgPhase, (unsigned long)g_dbgAi));
        }
    } else if (g_bossAllyOn) {
        RestoreConverted();
        sHook2->Restore();
        sHook->Restore();
        g_bossAllyOn = false;
    }
}

} // namespace SW
