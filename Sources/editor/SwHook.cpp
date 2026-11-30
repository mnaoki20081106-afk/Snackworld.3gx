// C++ / SwHook.cpp / CTRPF 3gx / Snack World Update build
#include "SwHook.hpp"
#include "JaraData.hpp"
#include "SwGame.hpp"
#include <CTRPluginFramework.hpp>
#include <cstdint>

using CTRPluginFramework::Process;

extern "C" {
    volatile SwCursorRecord g_swCursor = { 0, 0, 0, 0, 0, 0, 0 };
    void sw_stub_itemlist();
    void sw_stub_member();
    void sw_stub_dtor();
    void sw_stub_party();
}

namespace sw {

namespace {

struct Site {
    u32 addr;
    u32 orig0, orig1;
    void (*stub)();
    const char *what;   // status: [実測] item list only
};

// ldr pc, [pc, #-4] ; .word stub
constexpr u32 kLdrPcPc4 = 0xE51FF004;

const Site kSites[] = {
    { 0x0047D4C8, 0xE0850100, 0xE5905CD8, sw_stub_itemlist, "ywCLoopMenuItem (実測)" },
    { 0x00523C20, 0xE2841ECD, 0xE0810100, sw_stub_member,   "ywCLoopMenuMember (実測: スナック一覧でだけ止まる)" },
    { 0x0040F944, 0xE92D4070, 0xE1A04000, sw_stub_dtor,     "screen dtor (ROM)" },
    { 0x005C2B68, 0xE0850100, 0xE5905CD8, sw_stub_party,    "list 0x5C29EC (vt 0x7E1C08): おとも / ポケット候補 (ROM, 未実測)" },
};

bool g_installed = false;

} // namespace

int InstallCursorHooks()
{
    if (g_installed) return (int)(sizeof(kSites) / sizeof(kSites[0]));
    if (!IsSupportedBuild()) return 0;
    for (const Site &s : kSites) {
        u32 a = 0, b = 0;
        if (!Process::Read32(s.addr, a) || !Process::Read32(s.addr + 4, b)) return 0;
        if (a != s.orig0 || b != s.orig1) return 0;               // someone else patched it: write nothing
    }
    g_swCursor.screen = g_swCursor.index = g_swCursor.kind = 0;
    for (const Site &s : kSites) {
        // second word first: the site is not entered while the game is paused in the menu,
        // and the branch only becomes live once the first word is written.
        Process::Patch(s.addr + 4, (u32)(uintptr_t)s.stub);
        Process::Patch(s.addr, kLdrPcPc4);
    }
    g_installed = true;
    return (int)(sizeof(kSites) / sizeof(kSites[0]));
}

void RemoveCursorHooks()
{
    if (!g_installed) return;
    for (const Site &s : kSites) {
        Process::Patch(s.addr, s.orig0);
        Process::Patch(s.addr + 4, s.orig1);
    }
    g_swCursor.screen = g_swCursor.kind = 0;
    g_installed = false;
}

bool CursorHooksInstalled() { return g_installed; }

static bool ReadCursorTargetHook(CursorTarget &out);

static bool ReadHolderTarget(CursorTarget &out)
{
    u32 cur = 0, h = 0, copy = 0;
    if (!Process::Read32(hook::HolderCursorVar, cur) || cur > 7) return false;
    if (!Process::Read32(hook::HolderHandleVar, h) || !Process::Read32(hook::HolderHandleCopy, copy)) return false;
    if (h != copy || ((h >> 12) & 0xF) != inv::CatJara) return false;      // copy mismatch = holder not open
    out.kind = CursorKind::JaraHolder;
    out.handle = h;
    return true;
}

static bool ReadPartyTarget(CursorTarget &out)
{
    u32 t1 = 0, cur = 0, t2 = 0, h = 0;
    if (!Process::Read32(hook::PartyCursorTag, t1) || !Process::Read32(hook::PartyCursorVar, cur)) return false;
    if (!Process::Read32(hook::PartyHandleTag, t2) || !Process::Read32(hook::PartyHandleVar, h)) return false;
    if (t1 != 1 || t2 != 2 || cur > 31 || ((h >> 12) & 0xF) != snack::Category) return false;
    out.kind = CursorKind::PartySnack;
    out.handle = h;
    return true;
}

bool ReadCursorTarget(CursorTarget &out)
{
    out = CursorTarget();
    if (ReadCursorTargetHook(out)) return true;
    if (ReadHolderTarget(out)) return true;
    return ReadPartyTarget(out);
}

static bool ReadCursorTargetHook(CursorTarget &out)
{
    out = CursorTarget();
    const u32 screen = g_swCursor.screen, index = g_swCursor.index, kind = g_swCursor.kind;
    if (!screen || !IsHeapPtr(screen)) return false;
    u32 want = 0;
    switch ((CursorKind)kind) {
    case CursorKind::ItemList:   want = hook::ItemListVt; break;
    case CursorKind::JaraHolder: want = hook::HolderVt;   break;
    case CursorKind::MemberList: want = hook::MemberVt;   break;
    case CursorKind::PartyList:  want = hook::PartyListVt; break;
    default: return false;
    }
    u32 vt = 0, count = 0, item = 0, handle = 0;
    if (!Process::Read32(screen, vt) || vt != want) return false;
    if (!Process::Read32(screen + hook::ScreenCount, count) || index >= count || count > 4096) return false;
    if (!Process::Read32(screen + hook::ScreenItems + index * 4, item)) return false;
    // The element is a pointer to an entry whose first word is the handle (資料の記述). If it turns out to be
    // the handle itself on hardware, accept that too: category bits must be jara (2) or snack (6).
    auto catOk = [](u32 h) { const u32 c = (h >> 12) & 0xF; return c == inv::CatJara || c == snack::Category; };
    // item+0 is either the handle, or a pointer to the jara / snack object (vtable, handle at +4).
    auto fromObj = [&](u32 obj) {
        u32 vt2 = 0, h = 0;
        if (!IsHeapPtr(obj) || !Process::Read32(obj, vt2) || !Process::Read32(obj + 4, h)) return false;
        if ((vt2 == jara::VTable || vt2 == snack::VTable) && catOk(h)) { handle = h; return true; }
        return false;
    };
    u32 first = 0;
    if (IsHeapPtr(item) && Process::Read32(item, first) && catOk(first)) handle = first;
    else if (IsHeapPtr(item) && fromObj(first)) {}
    else if (fromObj(item)) {}
    else if (IsHeapPtr(item) && Process::Read32(item + 4, first) && catOk(first)) handle = first;   // list 0x5C29EC: item+4 = handle
    else if (catOk(item)) handle = item;
    else return false;
    out.kind = (CursorKind)kind;
    out.handle = handle;
    return true;
}

std::string g_openWhy;

std::string CursorDebugLine()
{
    const u32 screen = g_swCursor.screen, index = g_swCursor.index, kind = g_swCursor.kind;
    u32 vt = 0, count = 0, item = 0, w0 = 0;
    if (screen && IsHeapPtr(screen)) {
        Process::Read32(screen, vt);
        Process::Read32(screen + hook::ScreenCount, count);
        if (index < 4096) Process::Read32(screen + hook::ScreenItems + index * 4, item);
        if (IsHeapPtr(item)) Process::Read32(item, w0);
    }
    return CTRPluginFramework::Utils::Format("n%lu/%lu/%lu/%lu hk%d k%lu scr%08lX vt%08lX i%lu/%lu it%08lX w%08lX",
        (unsigned long)g_swCursor.hitsItem, (unsigned long)g_swCursor.hitsMember, (unsigned long)g_swCursor.clears,
        (unsigned long)g_swCursor.hitsParty, g_installed ? 1 : 0,
        (unsigned long)kind, (unsigned long)screen, (unsigned long)vt, (unsigned long)index, (unsigned long)count,
        (unsigned long)item, (unsigned long)w0);
}

} // namespace sw
