// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックをボスのAIで動かす
//
// ボス情報 = 0x4655E4(param id) → 0x6E8144: CHARA_PARAM の +0x34 & 4 がボス、+0x30 >> 20 がボス表（[mgr+0x34]、24 バイト）の番号。
// これが 0 でないキャラだけ、次の 3 つが動く。
//   0x496FB8  出撃生成 0x496A54: ボスのスクリプト seq/battle/boss/hs_<CHARAID>.xq を読む（CHARAID は CHARA_BASE から）
//   0x4DAC88  0x4DAC28: ボスのフェーズを設定（アクター +0x90D / +0x908。hackslash_boss_config 0x6EC7D8）
//   0x6E09C8  0x6E0990: フェーズのスクリプトを動かす
// スクリプトで動くキャラは、おともの AI（0x4DE06C で 0x5A47C0 を見て抜ける）を通らない。
// ボスのスナック（snack.csv の group ボス）は敵のボスとは別の CHARA_PARAM で、ボス情報が無い。
// v1.0.91 は 0x496FB8 だけ通したので、スクリプトは読まれておとも AI は止まったが、フェーズが無く突っ立っていた。
// ON の間、この 3 か所だけ sw_boss_ally_lookup を通し、ボスのスナックには同じ CHARA_BASE の敵ボスの param のボス情報を返す。
// ほかの 0x4655E4 の呼び出し（ターゲット・UI など）は触らないので、ステージのボス扱いにはならない。
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" void sw_stub_boss_spawn(void);
extern "C" void sw_stub_boss_phase(void);
extern "C" void sw_stub_boss_tick(void);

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
constexpr u32 kParamRoot  = 0x00804D78;
constexpr u32 kRecSize    = 76;
using FnBossInfo   = u32 (*)(u32 paramId);                 // 0x4655E4
using FnParamFind  = u32 (*)(u32 mgr, u32 id, u32 zero);  // 0x6E7D18

inline u32 R32(u32 a) { return *reinterpret_cast<volatile u32 *>(a); }
inline u16 R16(u32 a) { return *reinterpret_cast<volatile u16 *>(a); }
inline u8  R8(u32 a)  { return *reinterpret_cast<volatile u8 *>(a); }

bool IsBossSnackParam(u32 id) {
    for (u32 x : kBossSnackParams)
        if (x == id) return true;
    return false;
}

// 0x6E8144 と同じ計算（レコードからボス表の行）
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

} // namespace

extern "C" u32 sw_boss_ally_lookup(u32 paramId) {
    const u32 orig = reinterpret_cast<FnBossInfo>(0x004655E4)(paramId);
    if (orig != 0 || !g_bossAllyOn || !IsBossSnackParam(paramId)) return orig;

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

namespace SW {
using namespace CTRPluginFramework;

namespace {
struct Site { u32 addr; u32 orig0, orig1; void (*stub)(void); };
const Site kSites[] = {
    {0x00496FB8, 0xEBFF3989, 0xE3500000, sw_stub_boss_spawn},   // bl 0x4655E4 / cmp r0,#0
    {0x004DAC88, 0xEBFE2A55, 0xE1B01000, sw_stub_boss_phase},   // bl 0x4655E4 / movs r1,r0
    {0x006E09C8, 0xEBF61305, 0xE1B01000, sw_stub_boss_tick},    // bl 0x4655E4 / movs r1,r0
};
CodePatch *sHooks[3] = {};
}

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (sHooks[0] == nullptr)
        for (int i = 0; i < 3; ++i)
            sHooks[i] = new CodePatch(kSites[i].addr, {0xE51FF004, reinterpret_cast<u32>(kSites[i].stub)});   // ldr pc,[pc,#-4]
    if (entry->IsActivated()) {
        if (!g_bossAllyOn) {
            for (const Site &s : kSites) {
                u32 w0 = 0, w1 = 0;
                Process::Read32(s.addr, w0);
                Process::Read32(s.addr + 4, w1);
                if (w0 != s.orig0 || w1 != s.orig1) {
                    OSD::Notify(Utils::Format("BossAlly: 0x%06X is not the expected code", s.addr));
                    entry->Disable();
                    return;
                }
            }
            for (auto &c : g_cache) c = Cache{0, 0, 0};
            g_bossAllyOn = true;
            for (CodePatch *h : sHooks) h->Apply();
        }
    } else if (g_bossAllyOn) {
        for (CodePatch *h : sHooks) h->Restore();
        g_bossAllyOn = false;
    }
}

} // namespace SW
