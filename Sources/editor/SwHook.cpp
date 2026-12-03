// C++ / SwHook.cpp / CTRPF 3gx / Snack World Update build
#include "SwHook.hpp"
#include "JaraData.hpp"
#include "SnackData.hpp"
#include "SwGame.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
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

// ジャラホルダーのスクリプト変数 { 型, カーソル 0..7 } … +0x28 { 型, ハンドル }。base = カーソルの型の位置
// （実測 0x0C1C5924。セッションによって場所が変わるので、合わなければ前後を探し直す）
static u32 sHolderBase = hook::HolderCursorVar - 4;
static bool sHolderJustFound = false;   // 探し直しで今見つかった（まだ毎フレームの記録が無い）

static bool OwnedJaraHandle(u32 h)
{
    if (((h >> 12) & 0xF) != inv::CatJara) return false;
    u32 id = 0;
    return ItemIdFromHandle(h, id);   // その枠のジャラのハンドルと一致し、ID が入っている
}

static bool HolderTypeOk(u32 t) { return t == 1 || t == 2; }

static bool HolderVarsAt(u32 base, u32 &cur, u32 &h)
{
    u32 t1 = 0, t2 = 0;
    if (!IsHeapPtr(base)) return false;
    if (!Process::Read32(base, t1) || !Process::Read32(base + 4, cur)) return false;
    if (!Process::Read32(base + 0x28, t2) || !Process::Read32(base + 0x2C, h)) return false;
    return HolderTypeOk(t1) && HolderTypeOk(t2) && cur <= 7 && OwnedJaraHandle(h);
}

// ホットキーを押したときだけ。いちばん近い候補を採る
static bool FindHolderVars()
{
    const u32 center = sHolderBase;
    const u32 lo = center > hook::PartyScanSpan ? center - hook::PartyScanSpan : 0;
    const u32 hi = center + hook::PartyScanSpan;
    u32 best = 0, bestDist = 0xFFFFFFFF;
    for (u32 page = lo & ~0xFFFu; page < hi; page += 0x1000) {
        if (!IsHeapPtr(page) || !Process::CheckAddress(page, MEMPERM_READ)) continue;
        // the pattern may cross into the next page: read only what is inside this page plus the next one if readable
        const bool nextOk = IsHeapPtr(page + 0x1000) && Process::CheckAddress(page + 0x1000, MEMPERM_READ);
        const volatile u32 *w = reinterpret_cast<const volatile u32 *>(page);
        const u32 n = nextOk ? 0x400 : 0x400 - 11;
        for (u32 i = 0; i < n; ++i) {
            if (!HolderTypeOk(w[i]) || w[i + 1] > 7 || !HolderTypeOk(w[i + 10])) continue;
            const u32 h = w[i + 11];
            if (((h >> 12) & 0xF) != inv::CatJara || !OwnedJaraHandle(h)) continue;
            const u32 a = page + i * 4;
            const u32 dist = a > center ? a - center : center - a;
            if (dist < bestDist) { best = a; bestDist = dist; }
        }
    }
    if (!best) return false;
    sHolderBase = best;
    sHolderJustFound = true;
    return true;
}

static bool ReadHolderTarget(CursorTarget &out, bool allowScan)
{
    u32 cur = 0, h = 0;
    if (!HolderVarsAt(sHolderBase, cur, h)) {
        if (!allowScan || !FindHolderVars() || !HolderVarsAt(sHolderBase, cur, h)) return false;
    }
    out.kind = CursorKind::JaraHolder;
    out.handle = h;
    return true;
}
static bool ReadHolderTarget(CursorTarget &out) { return ReadHolderTarget(out, true); }

// 編成（おとも / ポケット）に今入っているハンドルか。編成が読めないときは判定しない（true）
static bool InFormation(u32 h)
{
    u32 g = 0, obj = 0;
    if (!Process::Read32(hook::FormationGlob, g) || !IsHeapPtr(g) || !Process::Read32(g + 0x10, obj) || !IsHeapPtr(obj)) return true;
    for (u32 off = hook::FormationFirst; off < hook::FormationEnd; off += 4) {
        u32 v = 0;
        if (Process::Read32(obj + off, v) && v && (v & 0xFFFF) == (h & 0xFFFF)) return true;
    }
    return false;
}

// 所持スナックのハンドルか（スナックの入れ物で、その枠が使用中・vtable が合う・ハンドルが一致）
static bool OwnedSnack(u32 h)
{
    SnackAccess acc;
    SnackSlot s;
    if (!acc.Refresh() || !acc.Read(h & 0xFFF, s)) return false;
    u32 cur = 0;
    return Process::Read32(s.obj + snack::Handle, cur) && cur == h;
}

// おとも / ポケットのスナックとして使ってよいハンドルか。
// 編成 obj（+0x08..+0x7F）に入っているのはポケット側で、おともは入っていなかった（実機 v1.0.67: ポケットは開く、おともは開かない）。
// 編成に無くても、所持スナックのハンドルなら受け付ける
static bool PartySnackHandle(u32 h)
{
    if (((h >> 12) & 0xF) != snack::Category) return false;
    return InFormation(h) || OwnedSnack(h);
}

// スクリプト変数 { 1, cursor } { 2, handle } の並び。base = タグ 1 の位置
static bool PartyVarsAt(u32 base, u32 &h)
{
    u32 t1 = 0, cur = 0, t2 = 0;
    if (!Process::Read32(base, t1) || !Process::Read32(base + 4, cur)) return false;
    if (!Process::Read32(base + 8, t2) || !Process::Read32(base + 12, h)) return false;
    return t1 == 1 && t2 == 2 && cur <= 31 && PartySnackHandle(h);
}

static u32 sPartyBase = hook::PartyCursorTag;   // 最後に見つかった位置（最初は実測値）

// 実測アドレスで合わなければ、前後を探し直す（ホットキーを押したときだけ）。
// 候補は「編成に入っている、または所持しているスナックのハンドル」を持つものだけ。いちばん近いものを採る
static bool FindPartyVars()
{
    const u32 center = sPartyBase;
    const u32 lo = center > hook::PartyScanSpan ? center - hook::PartyScanSpan : 0;
    const u32 hi = center + hook::PartyScanSpan;
    u32 best = 0, bestDist = 0xFFFFFFFF;
    for (u32 page = lo & ~0xFFFu; page < hi; page += 0x1000) {
        if (!IsHeapPtr(page) || !Process::CheckAddress(page, MEMPERM_READ)) continue;
        const volatile u32 *w = reinterpret_cast<const volatile u32 *>(page);
        for (u32 i = 0; i + 3 < 0x400; ++i) {
            if (w[i] != 1 || w[i + 2] != 2 || w[i + 1] > 31) continue;
            const u32 h = w[i + 3];
            if (!PartySnackHandle(h)) continue;
            const u32 a = page + i * 4;
            const u32 dist = a > center ? a - center : center - a;
            if (dist < bestDist) { best = a; bestDist = dist; }
        }
    }
    if (!best) return false;
    sPartyBase = best;
    return true;
}

static bool ReadPartyTarget(CursorTarget &out, bool allowScan)
{
    u32 h = 0;
    if (!PartyVarsAt(sPartyBase, h)) {
        if (!allowScan || !FindPartyVars() || !PartyVarsAt(sPartyBase, h)) return false;
    }
    out.kind = CursorKind::PartySnack;
    out.handle = h;
    return true;
}
static bool ReadPartyTarget(CursorTarget &out) { return ReadPartyTarget(out, true); }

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

// ハンドル → 所持品のプール（[[0x804CD0]+0x10] + 4 + カテゴリ*0x2C）→ 1 件の +4 がハンドル、+8 が ID。カテゴリを問わない
bool ItemIdFromHandle(u32 handle, u32 &id)
{
    id = 0;
    const u32 cat = (handle >> 12) & 0xF, slot = handle & 0xFFF;
    if (cat >= 0x17) return false;
    u32 g = 0, box = 0, pool = 0, h = 0, v = 0;
    u16 cap = 0, stride = 0;
    if (!Process::Read32(snack::Global, g) || !IsHeapPtr(g) || !Process::Read32(g + 0x10, box) || !IsHeapPtr(box)) return false;
    const u32 d = box + inv::CatBase + cat * inv::CatStride;
    if (!Process::Read32(d + inv::PoolPtr, pool) || !IsHeapPtr(pool)) return false;
    if (!Process::Read16(d + inv::Capacity, cap) || !Process::Read16(d + inv::ElemStride, stride) || stride < 0xC) return false;
    if (slot >= cap) return false;
    const u32 obj = pool + slot * stride;
    if (!Process::Read32(obj + 4, h) || (h & 0xFFFF) != (handle & 0xFFFF)) return false;
    if (!Process::Read32(obj + 8, v) || v == 0) return false;
    id = v;
    return true;
}

bool ReadItemListMaster(u32 &id, u8 &type)
{
    id = 0; type = 0;
    const u32 screen = g_swCursor.screen, index = g_swCursor.index;
    if ((CursorKind)g_swCursor.kind != CursorKind::ItemList || !screen || !IsHeapPtr(screen)) return false;
    u32 vt = 0, count = 0, entry = 0, rec = 0, mid = 0, handle = 0;
    if (!Process::Read32(screen, vt) || vt != hook::ItemListVt) return false;
    if (!Process::Read32(screen + hook::ScreenCount, count) || count > 4096 || index >= count) return false;
    if (!Process::Read32(screen + hook::ScreenItems + index * 4, entry) || !IsHeapPtr(entry)) return false;
    // 1) 要素 +4 = マスター（ネイティブ 0x47D594 は 0 の場合を飛ばしている = 無いことがある）
    if (Process::Read32(entry + 4, rec) && rec >= 0x00100000 && !(rec & 3) && Process::Read32(rec, mid) && mid != 0) {
        u8 t = 0;
        if (Process::Read8(rec + 0xC, t)) {
            switch (t) {   // item_config の values[4]
            case 0x0A: case 0x14: case 0x1E: case 0x28: case 0x32: case 0x3C: case 0x46: case 0x50: case 0x5A: case 0x64:
                id = mid; type = t; return true;
            default: break;
            }
        }
    }
    // 2) 要素 +0 = ハンドル → 所持品の 1 件の ID
    if (Process::Read32(entry, handle) && ItemIdFromHandle(handle, id)) return true;
    return false;
}

namespace {
u32 sFrame = 0;
u32 sLastHits = 0xFFFFFFFF, sLastHolder = 0xFFFFFFFF, sLastHolderCur = 0xFFFFFFFF, sLastParty = 0xFFFFFFFF;
u32 sStamp[3] = { 0, 0, 0 };   // 0 hook, 1 holder, 2 party
}

void PollCursorSources()
{
    ++sFrame;
    const u32 hits = g_swCursor.hitsItem + g_swCursor.hitsMember + g_swCursor.hitsParty;
    if (hits != sLastHits) { if (sLastHits != 0xFFFFFFFF) sStamp[0] = sFrame; sLastHits = hits; }
    u32 h = 0, c = 0;
    Process::Read32(sHolderBase + 0x2C, h);
    Process::Read32(sHolderBase + 4, c);
    if (h != sLastHolder || c != sLastHolderCur) {
        if (sLastHolder != 0xFFFFFFFF) sStamp[1] = sFrame;
        sLastHolder = h; sLastHolderCur = c;
    }
    u32 p = 0;
    Process::Read32(sPartyBase + 12, p);
    if (p != sLastParty) { if (sLastParty != 0xFFFFFFFF) sStamp[2] = sFrame; sLastParty = p; }
}

bool ItemListIsLatest()
{
    return sStamp[0] >= sStamp[1];   // ジャラホルダーより新しければ（パーティの変数はアイテムリストと関係なく動くので見ない）
}

std::vector<CursorTarget> ReadCursorTargets()
{
    struct Cand { u32 stamp; CursorTarget t; };
    std::vector<Cand> c;
    CursorTarget t;
    if (ReadCursorTargetHook(t)) c.push_back({ sStamp[0], t });
    // ホルダーの変数は閉じた後も残るので、アイテムリストのカーソルより後に動いた時（または今見つけた時）だけ使う
    sHolderJustFound = false;
    if (ReadHolderTarget(t) && (sStamp[1] >= sStamp[0] || sHolderJustFound)) c.push_back({ sStamp[1], t });
    if (ReadPartyTarget(t)) c.push_back({ sStamp[2], t });
    std::stable_sort(c.begin(), c.end(), [](const Cand &a, const Cand &b) { return a.stamp > b.stamp; });
    std::vector<CursorTarget> out;
    for (const Cand &x : c) {
        bool dup = false;
        for (const CursorTarget &y : out) if (y.handle == x.t.handle) dup = true;
        if (!dup) out.push_back(x.t);
    }
    return out;
}

std::string g_openWhy;

std::string CursorDebugLine()
{
    u32 hc = 0, hh = 0, hcopy = 0;
    Process::Read32(sHolderBase + 4, hc); Process::Read32(sHolderBase + 0x2C, hh); hcopy = sHolderBase;
    const std::string holder = CTRPluginFramework::Utils::Format(" | hold c%lu h%08lX at%08lX st%lu/%lu/%lu", (unsigned long)hc,
        (unsigned long)hh, (unsigned long)hcopy, (unsigned long)sStamp[0], (unsigned long)sStamp[1], (unsigned long)sStamp[2]);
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
        (unsigned long)item, (unsigned long)w0) + holder;
}

} // namespace sw
