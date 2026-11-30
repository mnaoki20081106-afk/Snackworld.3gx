// C++ / SnackData.hpp / CTRPF 3gx / Snack World Update build — snack (companion) records
#pragma once

#include <3ds/types.h>
#include <array>
#include <string>
#include <vector>

namespace sw {

struct SnackRecord {                      // copy of obj+4 .. obj+0x5F
    std::array<u8, 0x5C> raw{};
    u32 Get32(u32 objOff) const;
    u16 Get16(u32 objOff) const;
    u8  Get8(u32 objOff) const;
    void Set32(u32 objOff, u32 v);
    void Set16(u32 objOff, u16 v);
    void Set8(u32 objOff, u8 v);
    u32 ParamId() const;
    u32 Limit() const;                    // 0..2
    void SetLimit(u32 st);
    u32 Kizuna() const;                   // points, 20 = half heart
    void SetKizuna(u32 pt);               // keeps bits10-15
};

u32 KizunaCapFor(u32 limitStage);         // 120 / 200 / 280

struct SnackSlot {
    u32 slot = 0;
    u32 obj = 0;
    SnackRecord rec;
};

class SnackAccess {
public:
    bool Refresh();
    bool Read(u32 slot, SnackSlot &out) const;
    bool ListOwned(std::vector<SnackSlot> &out) const;
    // Writes only +0x08 (param id), +0x0F bits4-6 (limit) and +0x10 bits0-9 (kizuna), after re-reading
    // the slot and checking that vtable, handle and address are unchanged.
    bool Write(const SnackSlot &s) const;
    // For the debug notify: "cap pool use vt h" of one slot (raw reads, no checks)
    std::string Peek(u32 slot) const;
private:
    bool SlotInUse(u32 slot) const;
    u32 _pool = 0, _cap = 0, _stride = 0, _bits = 0;
};

} // namespace sw
