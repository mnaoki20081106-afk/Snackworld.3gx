// C++ / JaraData.cpp / CTRPF 3gx / Snack World Update build
#include "JaraData.hpp"
#include "SwGame.hpp"
#include <CTRPluginFramework.hpp>
#include <cstring>

using CTRPluginFramework::Process;

namespace sw {

bool IsHeapPtr(u32 p)
{
    if (p & 3) return false;
    return (p >= 0x08000000 && p < 0x10000000)       // app heap
        || (p >= 0x14000000 && p < 0x1C000000)       // linear heap (old 3DS layout)
        || (p >= 0x30000000 && p < 0x40000000);      // linear heap (new layout)
}

static bool rd32(u32 a, u32 &v) { return Process::Read32(a, v); }
static bool rd16(u32 a, u16 &v) { return Process::Read16(a, v); }
static bool rd8(u32 a, u8 &v)   { return Process::Read8(a, v); }

bool IsSupportedBuild()
{
    u32 a = 0, b = 0;
    if (!rd32(build::CheckAddr, a) || !rd32(build::CheckAddr2, b)) return false;
    return a == build::CheckValue && b == build::CheckValue2;
}

u32 JaraRecord::Get32(u32 o) const { u32 v; std::memcpy(&v, &raw[o - 4], 4); return v; }
void JaraRecord::Set32(u32 o, u32 v) { std::memcpy(&raw[o - 4], &v, 4); }
u8 JaraRecord::Get8(u32 o) const { return raw[o - 4]; }
void JaraRecord::Set8(u32 o, u8 v) { raw[o - 4] = v; }
u32 JaraRecord::MasterId() const { return Get32(jara::MasterId); }
u32 JaraRecord::Level() const { return (Get8(jara::Flags0) >> jara::LevelShift) & jara::LevelMask; }
void JaraRecord::SetLevel(u32 lv)
{
    u8 b = Get8(jara::Flags0);
    b = (u8)((b & ~(jara::LevelMask << jara::LevelShift)) | ((lv & jara::LevelMask) << jara::LevelShift));
    Set8(jara::Flags0, b);
}

u32 JaraRecord::ColorId() const { return Get8(jara::ColorId); }
void JaraRecord::SetColorId(u32 c) { Set8(jara::ColorId, (u8)c); }
u32 JaraRecord::Limit() const { return (Get8(jara::Flags1) >> jara::LimitShift) & jara::LimitMask; }
void JaraRecord::SetLimit(u32 st)
{
    u8 b = Get8(jara::Flags1);
    b = (u8)((b & ~(jara::LimitMask << jara::LimitShift)) | ((st & jara::LimitMask) << jara::LimitShift));
    Set8(jara::Flags1, b);
}

int JaraColors::StepOf(u32 c) const
{
    for (u32 i = 0; i < count; ++i) if (id[i] == c) return (int)i;
    return -1;
}

u32 LevelCapFor(u32 st) { return jcolor::LevelCap[st > 2 ? 2 : st]; }

u32 LimitNeededFor(u32 lv)
{
    for (u32 st = 0; st < 3; ++st) if (lv <= jcolor::LevelCap[st]) return st;
    return 2;
}

bool JaraAccess::ReadColors(u32 masterId, JaraColors &out) const
{
    out = JaraColors();
    MasterRec m;
    if (!FindMaster(masterId, m) || m.type != db::Weapon.type) return false;
    u32 lo = 0; u8 hi = 0;
    if (!rd32(m.addr + db::RecColors, lo) || !rd8(m.addr + db::RecColors2, hi)) return false;
    for (u32 i = 0; i < jcolor::MaxSteps; ++i) {
        const u32 c = i < 8 ? (lo >> (i * 4)) & 0xF : (hi >> ((i - 8) * 4)) & 0xF;
        if (c == 0 || c > 11) break;                 // list ends at the first empty step
        out.id[out.count++] = (u8)c;
    }
    return out.count > 0;
}

bool JaraAccess::Refresh()
{
    _inv = _db = _pool = _cap = _stride = _bits = _nbits = 0;
    u32 g = 0, inv = 0, gd = 0, db = 0;
    if (!rd32(glob::Inventory, g) || !IsHeapPtr(g) || !rd32(g + 0x10, inv) || !IsHeapPtr(inv)) return false;
    if (!rd32(glob::ItemDb, gd) || !IsHeapPtr(gd) || !rd32(gd + 0x10, db) || !IsHeapPtr(db)) return false;

    const u32 desc = inv + inv::CatBase + inv::CatJara * inv::CatStride;
    u32 pool = 0, bits = 0, nbits = 0; u16 cap = 0, stride = 0;
    if (!rd32(desc + inv::PoolPtr, pool) || !IsHeapPtr(pool)) return false;
    if (!rd16(desc + inv::Capacity, cap) || !rd16(desc + inv::ElemStride, stride)) return false;
    if (!rd32(desc + inv::BitsetWords, bits) || !IsHeapPtr(bits)) return false;
    if (!rd32(desc + inv::BitsetBits, nbits)) return false;
    if (cap != inv::JaraCapacity || stride != inv::JaraStride || nbits < cap) return false;

    _inv = inv; _db = db; _pool = pool; _cap = cap; _stride = stride; _bits = bits; _nbits = nbits;
    return true;
}

bool JaraAccess::SlotInUse(u32 slot) const
{
    u32 w = 0;
    if (slot >= _cap || !rd32(_bits + (slot >> 5) * 4, w)) return false;
    return (w >> (slot & 31)) & 1;
}

bool JaraAccess::Read(u32 slot, JaraSlot &out) const
{
    if (!_pool || slot >= _cap || !SlotInUse(slot)) return false;
    const u32 obj = _pool + slot * _stride;
    u32 vt = 0, handle = 0;
    if (!rd32(obj, vt) || vt != jara::VTable) return false;
    if (!rd32(obj + jara::Handle, handle)) return false;
    if ((handle & 0xFFF) != slot || ((handle >> 12) & 0xF) != inv::CatJara) return false;
    out.slot = slot;
    out.obj = obj;
    for (u32 i = 0; i < jara::RecordSize; i += 4) {
        u32 v = 0;
        if (!rd32(obj + 4 + i, v)) return false;
        std::memcpy(&out.rec.raw[i], &v, 4);
    }
    return true;
}

bool JaraAccess::ListOwned(std::vector<JaraSlot> &out) const
{
    out.clear();
    if (!_pool) return false;
    for (u32 s = 0; s < _cap; ++s) {
        JaraSlot js;
        if (Read(s, js)) out.push_back(js);
    }
    return true;
}

bool JaraAccess::Write(const JaraSlot &s, const JaraRecord &base) const
{
    JaraSlot cur;
    if (!Read(s.slot, cur) || cur.obj != s.obj) return false;          // slot moved or freed
    if (cur.rec.Get32(jara::Handle) != s.rec.Get32(jara::Handle)) return false;
    // Only bytes the editor changed (s vs. the record as it was opened) are written; the handle never.
    for (u32 o = jara::MasterId; o < 4 + jara::RecordSize; o += 4) {
        const u32 v = s.rec.Get32(o), b = base.Get32(o);
        if (v == b) continue;
        if (o != jara::Flags0) {                                        // id words: written whole (game is paused)
            if (!Process::Write32(s.obj + o, v)) return false;
            continue;
        }
        for (u32 k = 0; k < 4; ++k)
            if (s.rec.Get8(o + k) != base.Get8(o + k) && !Process::Write8(s.obj + o + k, s.rec.Get8(o + k))) return false;
    }
    return true;
}

bool JaraAccess::ListMaster(std::vector<MasterRec> &out) const
{
    out.clear();
    if (!_db) return false;
    for (const db::Kind &k : { db::Weapon, db::Using }) {
        u32 arr = 0; u16 cnt16 = 0;
        if (!rd32(_db + k.tableOff + db::TableArray, arr) || !rd16(_db + k.tableOff + db::TableCount, cnt16))
            continue;
        const s16 cnt = (s16)cnt16;
        if (!IsHeapPtr(arr) || cnt <= 0 || cnt > 0x1000) continue;
        for (s16 i = 0; i < cnt; ++i) {
            MasterRec m;
            m.addr = arr + (u32)i * k.stride;
            m.index = (u32)i;
            if (!rd32(m.addr + db::RecId, m.id) || !rd8(m.addr + db::RecType, m.type)) continue;
            rd8(m.addr + db::RecSubType, m.subType);
            if (m.id == 0 || m.type != k.type) continue;
            out.push_back(m);
        }
    }
    return !out.empty();
}

bool JaraAccess::FindMaster(u32 id, MasterRec &out) const
{
    std::vector<MasterRec> all;
    if (!ListMaster(all)) return false;
    for (const MasterRec &m : all) if (m.id == id) { out = m; return true; }
    return false;
}

bool JaraAccess::ReadMasterRaw(const MasterRec &m, std::vector<u8> &out) const
{
    const u32 size = (m.type == db::Weapon.type) ? db::Weapon.stride : db::Using.stride;
    out.assign(size, 0);
    for (u32 i = 0; i < size; i += 4) {
        u32 v = 0;
        if (!rd32(m.addr + i, v)) return false;
        std::memcpy(&out[i], &v, 4);
    }
    return true;
}

std::string JaraAccess::Peek(u32 slot) const
{
    u32 vt = 0, h = 0;
    const u32 obj = _pool + slot * _stride;
    if (_pool) { Process::Read32(obj, vt); Process::Read32(obj + 4, h); }
    return CTRPluginFramework::Utils::Format("cap%lu use%d vt%08lX h%08lX", (unsigned long)_cap, SlotInUse(slot) ? 1 : 0,
                                             (unsigned long)vt, (unsigned long)h);
}

} // namespace sw
