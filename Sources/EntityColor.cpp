// EntityColor.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — エンティティ色変更
//
// キャラの表（自分・仲間・敵・町の人・宝箱など 64 体）のモデルに 1 色を掛ける。本体は EntityPaint.s。
// 掛け算なので、白い所はその色そのまま、暗い所は暗いまま。0 = 黒。地形・背景・メニューは別の物なので染まらない。
// フックは一度入れたら OFF でも残す（OFF の後に色を 1 に戻す仕事をするため）
#include "EntityColor.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include <cstring>

extern "C" {
void sw_entity_color();
volatile u32 sw_entity_color_state[4] = {0, 0x3F8000A5, 0x3F8000A5, 0x3F8000A5};   // ON, r, g, b
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kHook = 0x003E445C, kRelay = 0x007924B4, kOriginal = 0xEB0146BD;   // bl 0x435F58
CodePatch sRelay(kRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_entity_color)});
CodePatch sHook(kHook, {MakeBL(kHook, kRelay)});

// 0〜255 → 0〜1 の float。下 8 ビットは「このコードが書いた」印。0 は非正規化数を避けて小さい値にする
u32 Tagged(u8 v) {
    const float f = v ? v / 255.0f : 3.0e-5f;
    u32 bits;
    std::memcpy(&bits, &f, 4);
    return (bits & ~0xFFu) | 0xA5;
}
} // namespace

// 毎フレーム呼んでよい（ゲーミング用）。OFF は次にゲームが動いたフレームで元の色に戻る
void SetEntityColor(bool on, u8 r, u8 g, u8 b) {
    if (!on) {
        sw_entity_color_state[0] = 0;
        return;
    }
    if (!IsSupportedBuild()) return;
    if (!sHook.IsApplied()) {
        u32 now = 0, cave[2] = {1, 1};
        if (!Process::Read32(kHook, now) || now != kOriginal) return;
        if (!sRelay.IsApplied() && (!Process::Read32(kRelay, cave[0]) || !Process::Read32(kRelay + 4, cave[1]) || cave[0] || cave[1])) return;
        if (!sRelay.Apply() || !sHook.Apply()) return;
    }
    sw_entity_color_state[1] = Tagged(r);
    sw_entity_color_state[2] = Tagged(g);
    sw_entity_color_state[3] = Tagged(b);
    sw_entity_color_state[0] = 1;
}

} // namespace SW
