// 味方にしたボスが技で戦う → Sources/BossAllyStub.s
// 書き換えた1命令 → 中継（0x792AB8〜0x792AFF 会心の後、0x792E44〜0x792E5B チャージの後）→ 本体。中継は OFF でも残す
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

extern "C" {
    void sw_ally_model();
    void sw_ally_setup();
    void sw_ally_party();
    void sw_ally_slots();
    void sw_ally_seal();
    void sw_ally_usable();
    void sw_ally_dodge();
    void sw_ally_script();
    void sw_ally_wait();
    void sw_ally_cancel();
    void sw_ally_start();
    void sw_ally_pause();
}

namespace SW {
using namespace CTRPluginFramework;
namespace {
struct Hook {
    u32 site, orig, relay;
    void (*stub)();
    bool call;          // true = BL
};
// 先頭（仲間の後処理）は再生器の無い仲間がいると落ちるのを防ぐ物。ボスを出したまま OFF にしても困らないよう、入れたら外さない
const Hook kHooks[] = {
    {0x004991D4, 0x0A00001C, 0x00792E44, sw_ally_party,  false},
    {0x00506964, 0xE5D00004, 0x00792AB8, sw_ally_slots,  false},
    {0x005047E0, 0xE5D12004, 0x00792AC0, sw_ally_seal,   false},
    {0x005048A8, 0xE5900004, 0x00792AC8, sw_ally_usable, false},
    {0x005B78CC, 0xE5D70004, 0x00792AD0, sw_ally_dodge,  false},
    {0x005E016C, 0xE5D20004, 0x00792AD8, sw_ally_script, false},
    {0x005B634C, 0xE5D51004, 0x00792AE0, sw_ally_wait,   false},
    {0x005B6AFC, 0xE5D50004, 0x00792AE8, sw_ally_cancel, false},
    {0x004E6B0C, 0xE5D40004, 0x00792AF0, sw_ally_start,  false},
    {0x005B6DB8, 0xE5940004, 0x00792AF8, sw_ally_pause,  false},
    {0x00498E54, 0xEBFE49F9, 0x00792E4C, sw_ally_setup,  true},
    {0x00498D5C, 0xEB054D0D, 0x00792E54, sw_ally_model,  true},
};

bool InstallRelays(void) {
    static bool done = false;
    if (done)
        return true;
    for (const Hook &h : kHooks) {
        u32 v = 0;
        if (!Process::Read32(h.site, v) || v != h.orig)
            return false;
    }
    for (const Hook &h : kHooks) {
        const u32 relay[2] = {0xE51FF004, reinterpret_cast<u32>(h.stub)};
        if (!Process::Patch(h.relay, const_cast<u32 *>(relay), sizeof(relay)))
            return false;
    }
    done = Process::Patch(kHooks[0].site, MakeB(kHooks[0].site, kHooks[0].relay));
    return done;
}
} // namespace

// ON の後に作られたスナックから効く
void BossAlly(MenuEntry *entry) {
    static bool on = false;
    const bool want = entry->IsActivated();
    if (want == on || !IsSupportedBuild() || (want && !InstallRelays()))
        return;
    for (u32 i = 1; i < sizeof(kHooks) / sizeof(kHooks[0]); i++) {
        const Hook &h = kHooks[i];
        Process::Patch(h.site, !want ? h.orig : h.call ? MakeBL(h.site, h.relay) : MakeB(h.site, h.relay));
    }
    on = want;
}
} // namespace SW
