// C++ / SnackData.cpp / CTRPF 3gx / Snack World Update build
#include "SnackData.hpp"
#include "JaraData.hpp"
#include "SwGame.hpp"
#include <CTRPluginFramework.hpp>
#include <cstring>

using CTRPluginFramework::Process;

namespace sw {

u32 SnackRecord::Get32(u32 o) const { u32 v; std::memcpy(&v, &raw[o - 4], 4); return v; }
u16 SnackRecord::Get16(u32 o) const { u16 v; std::memcpy(&v, &raw[o - 4], 2); return v; }
u8  SnackRecord::Get8(u32 o) const { return raw[o - 4]; }
void SnackRecord::Set32(u32 o, u32 v) { std::memcpy(&raw[o - 4], &v, 4); }
void SnackRecord::Set16(u32 o, u16 v) { std::memcpy(&raw[o - 4], &v, 2); }
void SnackRecord::Set8(u32 o, u8 v) { raw[o - 4] = v; }
u32 SnackRecord::ParamId() const { return Get32(snack::ParamId); }
u32 SnackRecord::Limit() const { return (Get8(snack::LimitByte) >> snack::LimitShift) & snack::LimitMask; }
void SnackRecord::SetLimit(u32 st)
{
    u8 b = Get8(snack::LimitByte);
    b = (u8)((b & ~(snack::LimitMask << snack::LimitShift)) | ((st & snack::LimitMask) << snack::LimitShift));
    Set8(snack::LimitByte, b);
}
u32 SnackRecord::Kizuna() const { return Get16(snack::Kizuna) & snack::KizunaMask; }
void SnackRecord::SetKizuna(u32 pt)
{
    const u16 v = Get16(snack::Kizuna);
    Set16(snack::Kizuna, (u16)((v & ~snack::KizunaMask) | (pt & snack::KizunaMask)));
}

u32 KizunaCapFor(u32 st) { return snack::KizunaCap[st > 2 ? 2 : st]; }

static bool rd32(u32 a, u32 &v) { return Process::Read32(a, v); }
static bool rd16(u32 a, u16 &v) { return Process::Read16(a, v); }

bool SnackAccess::Refresh()
{
    _pool = _cap = _stride = _bits = 0;
    u32 g = 0, mgr = 0;
    if (!rd32(snack::Global, g) || !IsHeapPtr(g) || !rd32(g + 0x10, mgr) || !IsHeapPtr(mgr)) return false;
    const u32 desc = mgr + inv::CatBase + snack::Category * inv::CatStride;     // = mgr + 0x10C (GetByHandle 0x1685FC と同じ計算)
    u32 pool = 0, bits = 0, nbits = 0; u16 cap = 0, stride = 0;
    if (!rd32(desc + inv::PoolPtr, pool) || !IsHeapPtr(pool)) return false;
    if (!rd16(desc + inv::Capacity, cap) || !rd16(desc + inv::ElemStride, stride)) return false;
    if (!rd32(desc + inv::BitsetWords, bits) || !IsHeapPtr(bits)) return false;
    if (!rd32(desc + inv::BitsetBits, nbits)) return false;
    if (cap < 300 || cap > 0x400 || stride != snack::Stride || nbits < cap) return false;   // 実測 cap 320 / stride 0x60
    _pool = pool; _cap = cap; _stride = stride; _bits = bits;
    return true;
}

bool SnackAccess::SlotInUse(u32 slot) const
{
    u32 w = 0;
    if (slot >= _cap || !rd32(_bits + (slot >> 5) * 4, w)) return false;
    return (w >> (slot & 31)) & 1;
}

bool SnackAccess::Read(u32 slot, SnackSlot &out) const
{
    if (!_pool || !SlotInUse(slot)) return false;
    const u32 obj = _pool + slot * _stride;
    u32 vt = 0, handle = 0;
    if (!rd32(obj, vt) || vt != snack::VTable || !rd32(obj + snack::Handle, handle)) return false;
    if ((handle & 0xFFF) != slot || ((handle >> 12) & 0xF) != snack::Category) return false;
    out.slot = slot;
    out.obj = obj;
    for (u32 i = 0; i < snack::RecordSize; i += 4) {
        u32 v = 0;
        if (!rd32(obj + 4 + i, v)) return false;
        std::memcpy(&out.rec.raw[i], &v, 4);
    }
    return true;
}

bool SnackAccess::ListOwned(std::vector<SnackSlot> &out) const
{
    out.clear();
    if (!_pool) return false;
    for (u32 s = 0; s < _cap; ++s) {
        SnackSlot x;
        if (Read(s, x)) out.push_back(x);
    }
    return true;
}

bool SnackAccess::Write(const SnackSlot &s) const
{
    SnackSlot cur;
    if (!Read(s.slot, cur) || cur.obj != s.obj || cur.rec.Get32(snack::Handle) != s.rec.Get32(snack::Handle)) return false;
    bool ok = true;
    if (s.rec.ParamId() != cur.rec.ParamId())
        ok &= Process::Write32(s.obj + snack::ParamId, s.rec.ParamId());
    if (s.rec.Limit() != cur.rec.Limit()) {
        SnackRecord r = cur.rec; r.SetLimit(s.rec.Limit());
        ok &= Process::Write8(s.obj + snack::LimitByte, r.Get8(snack::LimitByte));
    }
    if (s.rec.Kizuna() != cur.rec.Kizuna()) {
        SnackRecord r = cur.rec; r.SetKizuna(s.rec.Kizuna());
        ok &= Process::Write16(s.obj + snack::Kizuna, r.Get16(snack::Kizuna));
    }
    return ok;
}

std::string SnackAccess::Peek(u32 slot) const
{
    u32 vt = 0, h = 0;
    const u32 obj = _pool + slot * _stride;
    if (_pool) { Process::Read32(obj, vt); Process::Read32(obj + 4, h); }
    return CTRPluginFramework::Utils::Format("cap%lu use%d vt%08lX h%08lX", (unsigned long)_cap, SlotInUse(slot) ? 1 : 0,
                                             (unsigned long)vt, (unsigned long)h);
}

} // namespace sw
