// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックをボスのAIで動かす
//
// 敵もスナックも出撃生成 0x496A54 で作られ、何者として作るかは生成要求 +8 の CHARA_PARAM id だけで決まる:
//   - 技の枠（キャラ +0x174 の +0xD48）… param の技の表から
//   - ボス情報（0x4655E4）… param の +0x34 & 4 / +0x30 >> 20
//     → 出撃時のフェーズ設定 0x4DAC28（記録 +0x908 = フェーズの AI 設定、+0x90D = フェーズ）
//     → AI の設定を選ぶ 0x565420（+0x908 → ボス情報 +0 → おとも）
//     → ボスのスクリプト hs_<CHARAID>.xq（0x496FB8）
// ボスのスナック（snack.csv の group ボス）は敵のボスとは別の param で、技の枠もフェーズも無く、おともの AI で動いていた
// （v1.0.100〜103 で AI 設定だけ差し替えたら、技を選べず止まった）。
// ON の間、0x496AC4 で生成要求 +8 を読むところを差し替え、ボスのスナックなら同じ CHARA_BASE でボスの印がある
// 敵の param id に置き換える（要求 +8 にも書き戻す）。陣営（要求 +4 / +0x28）はそのままなので味方のまま。
// 出撃したときに決まるので、ON にしてからスナックを呼び出す。
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" void sw_stub_boss_spawn(void);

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

// CHARA_PARAM の管理 = [[0x804D78]+0x10]。レコードの表 = [mgr+0x1C]、数 = s16 [mgr+0x2A]、1 件 76 バイト
constexpr u32 kParamRoot = 0x00804D78;
constexpr u32 kRecSize   = 76;
using FnParamFind = u32 (*)(u32 mgr, u32 id, u32 zero);  // 0x6E7D18

inline u32 R32(u32 a) { return *reinterpret_cast<volatile u32 *>(a); }
inline u16 R16(u32 a) { return *reinterpret_cast<volatile u16 *>(a); }
inline u8  R8(u32 a)  { return *reinterpret_cast<volatile u8 *>(a); }

bool IsBossSnackParam(u32 id) {
    for (u32 x : kBossSnackParams)
        if (x == id) return true;
    return false;
}

// 0x6E8144 と同じ判定（ボスの印 +0x34 & 4 と、ボス表の番号 +0x30 >> 20 が表の中）
bool HasBossInfo(u32 mgr, u32 rec) {
    if (!(R8(rec + 0x34) & 4)) return false;
    const u32 idx = R32(rec + 0x30) >> 20;
    return R32(mgr + 0x34) != 0 && idx < R16(mgr + 0x30) && idx < R16(mgr + 0x32);
}

struct Cache { u32 mgr, from, to; };
Cache g_cache[4];
u32 g_cacheNext = 0;

} // namespace

volatile u32 g_dbgFrom = 0, g_dbgTo = 0, g_dbgSeq = 0;   // 何に置き換えたか（エントリが OSD に出す）

// 0x496AC4 の代わり。ボスのスナックの param id なら、同じ CHARA_BASE の敵ボスの param id を返す（無ければそのまま）
extern "C" u32 sw_boss_spawn_param(u32 id) {
    if (!g_bossAllyOn || !IsBossSnackParam(id)) return id;
    const u32 root = R32(kParamRoot);
    if (root == 0) return id;
    const u32 mgr = R32(root + 0x10);
    if (mgr == 0) return id;
    u32 to = 0;
    bool cached = false;
    for (const Cache &c : g_cache)
        if (c.mgr == mgr && c.from == id) { to = c.to; cached = true; break; }
    if (!cached) {
        const FnParamFind find = reinterpret_cast<FnParamFind>(0x006E7D18);
        const u32 rec = find(mgr, id, 0);
        if (rec != 0) {
            const u32 base = R32(rec + 4);   // CHARA_BASE id
            const u32 arr = R32(mgr + 0x1C);
            const s32 n = static_cast<s16>(R16(mgr + 0x2A));
            for (s32 i = 0; arr != 0 && i < n && to == 0; ++i) {
                const u32 r = arr + static_cast<u32>(i) * kRecSize;
                if (r == rec || R32(r + 4) != base || !HasBossInfo(mgr, r)) continue;
                const u32 key = R32(r);              // レコードの先頭 = param id（引き直して同じレコードか確かめる）
                if (key != 0 && find(mgr, key, 0) == r) to = key;
            }
        }
        g_cache[g_cacheNext] = Cache{mgr, id, to};
        g_cacheNext = (g_cacheNext + 1) % 4;
    }
    if (g_dbgFrom != id || g_dbgTo != to) { g_dbgFrom = id; g_dbgTo = to; ++g_dbgSeq; }
    return to != 0 ? to : id;
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kSite = 0x00496AC4;
constexpr u32 kOrig0 = 0xE5950008, kOrig1 = 0xEBFD18E7;   // ldr r0,[r5,#8] / bl 0x3DCE6C
CodePatch *sHook = nullptr;
}

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (sHook == nullptr)
        sHook = new CodePatch(kSite, {0xE51FF004, reinterpret_cast<u32>(&sw_stub_boss_spawn)});   // ldr pc,[pc,#-4]
    if (entry->IsActivated()) {
        if (!g_bossAllyOn) {
            u32 w0 = 0, w1 = 0;
            Process::Read32(kSite, w0);
            Process::Read32(kSite + 4, w1);
            if (w0 != kOrig0 || w1 != kOrig1) {
                OSD::Notify("BossAlly: 0x496AC4 is not the expected code");
                entry->Disable();
                return;
            }
            for (auto &c : g_cache) c = Cache{0, 0, 0};
            g_bossAllyOn = true;
            sHook->Apply();
        }
        static u32 shown = 0;
        if (shown != g_dbgSeq) {
            shown = g_dbgSeq;
            if (g_dbgTo != 0)
                OSD::Notify(Utils::Format("BossAI: %08lX -> %08lX", (unsigned long)g_dbgFrom, (unsigned long)g_dbgTo));
            else
                OSD::Notify(Utils::Format("BossAI: %08lX no enemy boss param", (unsigned long)g_dbgFrom));
        }
    } else if (g_bossAllyOn) {
        sHook->Restore();
        g_bossAllyOn = false;
    }
}

} // namespace SW
