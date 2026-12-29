// EntityColor.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update v5 — エンティティ色変更、地形・街色変更
//
// キャラの表（自分・仲間・敵・町の人・宝箱など 64 体）のモデルに 1 色を掛ける。本体は EntityPaint.s。
// 掛け算なので、白い所はその色そのまま、暗い所は暗いまま。0 = 黒。
// 地形は、地図の本体と区画、置物 128 個のモデルに同じやり方で掛ける。空・メニューは染めない。
// フックは一度入れたら OFF でも残す（OFF の後に色を 1 に戻す仕事をするため）
#include "EntityColor.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include <cstring>

extern "C" {
void sw_entity_color();
void sw_terrain_color();
volatile u32 sw_entity_color_state[4] = {0, 0x3F8000A5, 0x3F8000A5, 0x3F8000A5};   // ON, r, g, b
volatile u32 sw_terrain_color_state[4] = {0, 0x3F8000A5, 0x3F8000A5, 0x3F8000A5};
}

namespace SW {
using namespace CTRPluginFramework;

namespace {
// 中継は「ldr pc」と行き先の 2 語。空きが少ないので、離れた 1 語ずつでもよい
struct Paint {
    volatile u32 *state;
    u32 site, original, jumpAt, targetAt;
    CodePatch target, jump, hook;
    Paint(volatile u32 *s, u32 at, u32 callee, u32 j, u32 t, void (*fn)())
        : state(s), site(at), original(MakeBL(at, callee)), jumpAt(j), targetAt(t), target(t, {reinterpret_cast<u32>(fn)}),
          jump(j, {t >= j + 8 ? 0xE59FF000 | (t - j - 8) : 0xE51FF000 | (j + 8 - t)}), hook(at, {MakeBL(at, j)}) {}
};
Paint sEntity(sw_entity_color_state, 0x003E445C, 0x00435F58, 0x007924B4, 0x007924B8, sw_entity_color);
Paint sTerrain(sw_terrain_color_state, 0x003EB66C, 0x003E5CEC, 0x007924BC, 0x0079253C, sw_terrain_color);

// 0〜255 → 0〜1 の float。下 8 ビットは「このコードが書いた」印。0 は非正規化数を避けて小さい値にする
u32 Tagged(u8 v) {
    const float f = v ? v / 255.0f : 3.0e-5f;
    u32 bits;
    std::memcpy(&bits, &f, 4);
    return (bits & ~0xFFu) | 0xA5;
}

bool IsFree(CodePatch &p, u32 addr) {
    u32 now = 1;
    return p.IsApplied() || (Process::Read32(addr, now) && now == 0);
}

void Set(Paint &p, bool on, u8 r, u8 g, u8 b) {
    if (!on) {
        p.state[0] = 0;
        return;
    }
    if (!IsSupportedBuild()) return;
    if (!p.hook.IsApplied()) {
        u32 now = 0;
        if (!Process::Read32(p.site, now) || now != p.original || !IsFree(p.target, p.targetAt) || !IsFree(p.jump, p.jumpAt)) return;
        if (!p.target.Apply() || !p.jump.Apply() || !p.hook.Apply()) return;
    }
    p.state[1] = Tagged(r);
    p.state[2] = Tagged(g);
    p.state[3] = Tagged(b);
    p.state[0] = 1;
}
} // namespace

// 毎フレーム呼んでよい（ゲーミング用）。OFF は次にゲームが動いたフレームで元の色に戻る
void SetEntityColor(bool on, u8 r, u8 g, u8 b) { Set(sEntity, on, r, g, b); }
void SetTerrainColor(bool on, u8 r, u8 g, u8 b) { Set(sTerrain, on, r, g, b); }

} // namespace SW
