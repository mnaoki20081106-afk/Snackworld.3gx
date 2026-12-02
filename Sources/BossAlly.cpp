// C++20 / BossAlly.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — ボススナックをボスのAIで動かす
//
// ボス（敵）は出撃生成 0x496A54 で 0x4655E4(param id) が 0 でないとき、ボスのスクリプト seq/battle/boss/hs_<CHARAID>.xq を
// 読み込み（0x5A481C → 0x5A4C54。CHARAID は CHARA_BASE id から作る）、スクリプトの管理 0x5A4E50 が次の更新で動かし始める。
// スクリプトで動くキャラは、おともの AI（0x4DE000、0x4DE06C で 0x5A47C0 を見て抜ける）を通らない。
// ボスのスナック（snack.csv の group ボス）は敵のボスとは別の CHARA_PARAM で、boss 情報（param+0x34 & 4）が無いので 0 が返り、
// おともの AI（回避・蘇生・ワザ）で動いていた。モーションの無いワザを選ぶので、ノーモーションの攻撃になる。
// ON の間、0x496FB8 の判定でボスのスナックにも 0 以外を返し、敵のボスと同じスクリプトを読み込ませる。
// 出撃したときに決まるので、ON にしてから呼び出したスナックに効く。
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" void sw_stub_boss_ally(void);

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

} // namespace

extern "C" u32 sw_boss_ally_check(u32 paramId) {
    if (!g_bossAllyOn) return 0;
    for (u32 id : kBossSnackParams)
        if (id == paramId) return 1;
    return 0;
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kSite = 0x00496FB8;
constexpr u32 kOrig[2] = {0xEBFF3989, 0xE3500000};   // bl 0x4655E4 / cmp r0,#0
CodePatch *sHook = nullptr;
}

void BossAlly(MenuEntry *entry) {
    if (!IsSupportedBuild()) return;
    if (sHook == nullptr)
        sHook = new CodePatch(kSite, {0xE51FF004, reinterpret_cast<u32>(&sw_stub_boss_ally)});   // ldr pc,[pc,#-4]
    if (entry->IsActivated()) {
        if (!g_bossAllyOn) {
            u32 w0 = 0, w1 = 0;
            Process::Read32(kSite, w0);
            Process::Read32(kSite + 4, w1);
            if (w0 != kOrig[0] || w1 != kOrig[1]) {
                OSD::Notify("BossAlly: 0x496FB8 is not the expected code");
                entry->Disable();
                return;
            }
            g_bossAllyOn = true;
            sHook->Apply();
        }
    } else if (g_bossAllyOn) {
        sHook->Restore();
        g_bossAllyOn = false;
    }
}

} // namespace SW
