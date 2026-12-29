// C++ / FashionData.cpp / CTRPF 3gx / Snack World Update build
#include "FashionData.hpp"
#include "SwGame.hpp"
#include <CTRPluginFramework.hpp>

using CTRPluginFramework::Process;

namespace sw {

namespace {
struct Kind { u8 type; u32 tableOff; u32 stride; };
constexpr Kind kKinds[] = { { 0x14, 0x28, 0x48 }, { 0x1E, 0x44, 0x48 }, { 0x28, 0x60, 0x40 } };   // 0x6D96D0
}

bool FashionAccess::Refresh()
{
    _inv = _db = 0;
    u32 g = 0, inv = 0, gd = 0, db = 0;
    if (!Process::Read32(glob::Inventory, g) || !IsHeapPtr(g) || !Process::Read32(g + 0x10, inv) || !IsHeapPtr(inv)) return false;
    if (!Process::Read32(glob::ItemDb, gd) || !IsHeapPtr(gd) || !Process::Read32(gd + 0x10, db) || !IsHeapPtr(db)) return false;
    _inv = inv; _db = db;
    return true;
}

bool FashionAccess::Read(u32 cat, u32 slot, FashionSlot &out) const
{
    if (!_inv || !fashion::IsCat(cat)) return false;
    const u32 d = _inv + inv::CatBase + cat * inv::CatStride;
    u32 pool = 0, bits = 0, w = 0;
    u16 cap = 0, stride = 0;
    if (!Process::Read32(d + inv::PoolPtr, pool) || !IsHeapPtr(pool)) return false;
    if (!Process::Read16(d + inv::Capacity, cap) || !Process::Read16(d + inv::ElemStride, stride) || stride < 0x10) return false;
    if (slot >= cap || !Process::Read32(d + inv::BitsetWords, bits) || !IsHeapPtr(bits)) return false;
    if (!Process::Read32(bits + (slot >> 5) * 4, w) || !((w >> (slot & 31)) & 1)) return false;
    FashionSlot s;
    s.obj = pool + slot * stride;
    if (!Process::Read32(s.obj + jara::Handle, s.handle) || s.Slot() != slot || s.Cat() != cat) return false;
    if (!Process::Read32(s.obj + jara::MasterId, s.id) || s.id == 0) return false;
    if (!Process::Read8(s.obj + jara::Flags0, s.flags) || !Process::Read8(s.obj + jara::ColorId, s.color)) return false;
    out = s;
    return true;
}

bool FashionAccess::ReadHandle(u32 handle, FashionSlot &out) const
{
    FashionSlot s;
    if (!Read(fashion::CatOf(handle), handle & 0xFFF, s) || s.handle != handle) return false;
    out = s;
    return true;
}

bool FashionAccess::ListOwned(std::vector<FashionSlot> &out) const
{
    out.clear();
    if (!_inv) return false;
    for (u32 cat = fashion::CatFirst; cat <= fashion::CatLast; ++cat) {
        u16 cap = 0;
        if (!Process::Read16(_inv + inv::CatBase + cat * inv::CatStride + inv::Capacity, cap) || cap > 0x1000) return false;
        FashionSlot s;
        for (u32 i = 0; i < cap; ++i) if (Read(cat, i, s)) out.push_back(s);
    }
    return true;
}

bool FashionAccess::Write(const FashionSlot &s, const FashionSlot &base) const
{
    FashionSlot cur;
    if (!ReadHandle(s.handle, cur) || cur.obj != s.obj) return false;     // 売った・入れ替わった
    if (s.id != base.id && !Process::Write32(s.obj + jara::MasterId, s.id)) return false;
    if (s.flags != base.flags && !Process::Write8(s.obj + jara::Flags0, s.flags)) return false;
    return s.color == base.color || Process::Write8(s.obj + jara::ColorId, s.color);
}

bool FashionAccess::ListMaster(std::vector<MasterRec> &out) const
{
    out.clear();
    if (!_db) return false;
    for (const Kind &k : kKinds) {
        u32 arr = 0;
        u16 cnt = 0;
        if (!Process::Read32(_db + k.tableOff + db::TableArray, arr) || !IsHeapPtr(arr)) continue;
        if (!Process::Read16(_db + k.tableOff + db::TableCount, cnt) || cnt > 0x1000) continue;
        for (u32 i = 0; i < cnt; ++i) {
            MasterRec m;
            m.addr = arr + i * k.stride;
            m.index = i;
            if (!Process::Read32(m.addr + db::RecId, m.id) || !Process::Read8(m.addr + db::RecType, m.type)) continue;
            if (m.id != 0 && m.type == k.type) out.push_back(m);
        }
    }
    return !out.empty();
}

bool FashionAccess::FindMaster(u32 id, MasterRec &out) const
{
    std::vector<MasterRec> all;
    ListMaster(all);
    for (const MasterRec &m : all) if (m.id == id) { out = m; return true; }
    return false;
}

bool FashionAccess::ReadColors(u32 id, JaraColors &out) const
{
    out = JaraColors();
    MasterRec m;
    u32 v = 0;
    if (!FindMaster(id, m) || !Process::Read32(m.addr + db::RecColors, v)) return false;
    const u32 steps = m.type == 0x28 ? 1 : fashion::MaxLevel;             // 0x6ED700
    for (u32 i = 0; i < steps; ++i) {
        const u32 c = (v >> (i * 4)) & 0xF;
        if (c == 0 || c > 11) break;
        out.id[out.count++] = (u8)c;
    }
    return out.count > 0;
}

void FixColor(FashionSlot &s, const JaraColors &cols)
{
    if (cols.count == 0) return;
    const int step = cols.StepOf(s.color);
    if (step < 0 || (cols.count > 1 && (u32)step >= s.Level())) s.color = cols.id[0];
}

} // namespace sw
