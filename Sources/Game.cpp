#include "Game.hpp"

namespace SW {
using namespace CTRPluginFramework;

bool IsSupportedBuild(void) {
    static int cached = -1;
    if (cached < 0) {
        u32 v = 0;
        cached = (Process::Read32(Addr::BuildCheck, v) && v == Addr::BuildCheckValue) ? 1 : 0;
    }
    return cached == 1;
}

u32 GetBattleManager(void) {
    u32 p = 0, m = 0;
    if (!Process::Read32(Addr::BattlePtr, p) || p == 0)
        return 0;
    if (!Process::Read32(p, m) || m == 0)
        return 0;
    return m;
}

u32 GetPlayerRecord(void) {
    u32 mgr = GetBattleManager();
    if (mgr == 0)
        return 0;

    u8 local = 0;
    if (!Process::Read8(mgr + 0xF, local) || local >= 4)
        return 0;

    u16 raw = 0;
    if (!Process::Read16(mgr + 0x337C0 + local * 0x2E0 + 4, raw))
        return 0;

    s16 idx = static_cast<s16>(raw);
    if (idx < 0 || idx >= 42)
        return 0;

    return mgr + 0x18160 + idx * 0xA70;
}

u32 GetPlayerChara(void) {
    u32 mgr = GetBattleManager();
    u32 rec = GetPlayerRecord();
    if (mgr == 0 || rec == 0)
        return 0;

    using GetCharaFn = u32 (*)(u32, u32);
    u32 chara = reinterpret_cast<GetCharaFn>(Addr::FnGetChara)(mgr + 0x35050, rec + 8);
    if (chara == 0 || !Process::CheckAddress(chara))
        return 0;
    return chara;
}

u32 GetApp(void) {
    u32 app = 0;
    if (!Process::Read32(Addr::AppPtr, app))
        return 0;
    return app;
}
} // namespace SW
