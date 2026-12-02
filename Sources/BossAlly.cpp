// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックをボスのAIで動かす
//
// 実機（2026-12-02、スカーギラン戦の BP）で分かった流れ:
//   0x4A1170 キャラの AI 更新 → 0x5B6F28 技を決める → 0x5B5EBC 実行 → 0x4E610C → 0x494754（行動パケット 種類5）
// 敵のボスもおとももこの同じ AI。違いは 0x5B6F28 が使う「AI の設定（プリセット）」:
//   味方側（記録 +4 & 3）は 0x5B77E4 で先に 0x565420(記録, キャラ) を呼ぶ。0x565420 は
//     1. 記録 +0x908（ボスのフェーズのデータ）があればそれ
//     2. 無ければ 0x56544C で 0x4655E4([キャラ+0x28] = CHARA_PARAM id) = ボス情報 → その +0 がボスの AI 設定
//     3. どちらも無ければ 0（敵側なら 0x5B6CB0 の設定）
//   0 なら 0x5B6CB0（おともの AI 設定）を使う。
// ボスのスナックは敵のボスと別の CHARA_PARAM なので 2 が 0 → おともの AI（回避・蘇生・スナックの技）で動いていた。
// ON の間、0x56544C の 1 か所だけ sw_boss_ally_lookup を通し、ボスのスナックには同じ CHARA_BASE の敵ボスの
// ボス情報を返す（→ +0 のボスの AI 設定で動く）。スクリプトやフェーズなど、ほかの 0x4655E4 の呼び出しは触らない。
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" void sw_stub_boss_ai(void);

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
using FnBossInfo  = u32 (*)(u32 paramId);                 // 0x4655E4
using FnParamFind = u32 (*)(u32 mgr, u32 id, u32 zero);  // 0x6E7D18

inline u32 R32(u32 a) { return *reinterpret_cast<volatile u32 *>(a); }
inline u16 R16(u32 a) { return *reinterpret_cast<volatile u16 *>(a); }
inline u8  R8(u32 a)  { return *reinterpret_cast<volatile u8 *>(a); }

bool IsBossSnackParam(u32 id) {
    for (u32 x : kBossSnackParams)
        if (x == id) return true;
    return false;
}

// 0x6E8144 と同じ計算（レコードからボス表の行。+0x34 & 4 がボス、+0x30 >> 20 が番号、表は [mgr+0x34] の 24 バイト）
u32 BossInfoOf(u32 mgr, u32 rec) {
    if (!(R8(rec + 0x34) & 4)) return 0;
    const u32 idx = R32(rec + 0x30) >> 20;
    const u32 list = R32(mgr + 0x34);
    if (idx >= R16(mgr + 0x30) || list == 0 || idx >= R16(mgr + 0x32)) return 0;
    return list + idx * 24;
}

struct Cache { u32 mgr, paramId, info; };
Cache g_cache[4];
u32 g_cacheNext = 0;


// 敵ボスのボス情報（同じ CHARA_BASE の敵ボスの param から）。無ければ 0
u32 EnemyBossInfoFor(u32 paramId) {
    const u32 root = R32(kParamRoot);
    if (root == 0) return 0;
    const u32 mgr = R32(root + 0x10);
    if (mgr == 0) return 0;
    for (const Cache &c : g_cache)
        if (c.mgr == mgr && c.paramId == paramId) return c.info;

    u32 info = 0;
    const u32 rec = reinterpret_cast<FnParamFind>(0x006E7D18)(mgr, paramId, 0);
    if (rec != 0) {
        const u32 base = R32(rec + 4);   // CHARA_BASE id
        const u32 arr = R32(mgr + 0x1C);
        const s32 n = static_cast<s16>(R16(mgr + 0x2A));
        for (s32 i = 0; arr != 0 && i < n && info == 0; ++i) {
            const u32 r = arr + static_cast<u32>(i) * kRecSize;
            if (r != rec && R32(r + 4) == base) info = BossInfoOf(mgr, r);
        }
    }
    g_cache[g_cacheNext] = Cache{mgr, paramId, info};
    g_cacheNext = (g_cacheNext + 1) % 4;
    return info;
}

// フェーズのあるボス（スカーギランなど）はボス情報 +0（AI 設定）が 0 で、敵としては出撃時の 0x4DAC28 が
// 記録 +0x908 にフェーズの AI 設定を入れて動いている（実機: スカーギランの +0x908 = 5689BA2F、+0x90D = 1）。
// 0x4DAC28 と同じ手順で最初のフェーズの AI 設定を求める:
//   [[戦闘+0x999FC]+0x10] → 0x6EC7D8(…, ボス ID = ボス情報 +4, 0) → +4 フェーズの表（12 バイト、数 u16 +8）の先頭 +0
using FnBossCfg = u32 (*)(u32 mgr, u32 id, u32 zero);   // 0x6EC7D8
u32 FirstPhasePreset(u32 info) {
    u32 p = R32(0x00804CA8);
    if (p == 0) return 0;
    const u32 battle = R32(p);
    if (battle == 0) return 0;
    const u32 m = R32(battle + 0x999FC);
    if (m == 0) return 0;
    const u32 cfgMgr = R32(m + 0x10);
    if (cfgMgr == 0) return 0;
    const u32 cfg = reinterpret_cast<FnBossCfg>(0x006EC7D8)(cfgMgr, R32(info + 4), 0);
    if (cfg == 0 || R16(cfg + 8) == 0) return 0;
    const u32 list = R32(cfg + 4);
    return list != 0 ? R32(list) : 0;
}

u32 g_fakeInfo[6];   // +0 だけ使われる（0x565454: ldrne r0,[r0]）

} // namespace

volatile u32 g_dbgParam = 0, g_dbgInfo = 0, g_dbgPreset = 0, g_dbgSeq = 0;   // 何を渡したか（エントリが OSD に出す）

// 0x56544C の代わり（0x565420 = AI 設定を選ぶ処理の中、ボス情報を引くところ）
// 実機（v1.0.102）: ボスのスナックの param でも元の 0x4655E4 がボス情報を返していた（+0 = 0）。
// なので元の結果があってもなくても、+0 が 0 なら最初のフェーズの AI 設定を入れた偽のボス情報を返す。
extern "C" u32 sw_boss_ally_lookup(u32 paramId) {
    const u32 orig = reinterpret_cast<FnBossInfo>(0x004655E4)(paramId);
    if (!g_bossAllyOn || !IsBossSnackParam(paramId)) return orig;
    const u32 info = orig != 0 ? orig : EnemyBossInfoFor(paramId);
    u32 ret = info, preset = info != 0 ? R32(info) : 0;
    if (info != 0 && preset == 0) {
        preset = FirstPhasePreset(info);   // フェーズのあるボス
        if (preset != 0) {
            g_fakeInfo[0] = preset;
            ret = reinterpret_cast<u32>(g_fakeInfo);
        }
    }
    if (g_dbgParam != paramId || g_dbgInfo != info || g_dbgPreset != preset) {
        g_dbgParam = paramId; g_dbgInfo = info; g_dbgPreset = preset; ++g_dbgSeq;
    }
    return ret;
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kSite = 0x0056544C;
constexpr u32 kOrig0 = 0xEBFC0064, kOrig1 = 0xE3500000;   // bl 0x4655E4 / cmp r0,#0
CodePatch *sHook = nullptr;
}

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (sHook == nullptr)
        sHook = new CodePatch(kSite, {0xE51FF004, reinterpret_cast<u32>(&sw_stub_boss_ai)});   // ldr pc,[pc,#-4]
    if (entry->IsActivated()) {
        if (!g_bossAllyOn) {
            u32 w0 = 0, w1 = 0;
            Process::Read32(kSite, w0);
            Process::Read32(kSite + 4, w1);
            if (w0 != kOrig0 || w1 != kOrig1) {
                OSD::Notify("BossAlly: 0x56544C is not the expected code");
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
            OSD::Notify(Utils::Format("BossAI param %08lX info %08lX AI %08lX", (unsigned long)g_dbgParam,
                                      (unsigned long)g_dbgInfo, (unsigned long)g_dbgPreset));
        }
    } else if (g_bossAllyOn) {
        sHook->Restore();
        g_bossAllyOn = false;
    }
}

} // namespace SW
