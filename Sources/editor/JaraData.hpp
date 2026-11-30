// C++ / JaraData.hpp / CTRPF 3gx / Snack World Update build — jara instance + master DB access
#pragma once

#include <3ds/types.h>
#include <array>
#include <string>
#include <vector>

namespace sw {

bool IsSupportedBuild();

struct JaraRecord {                       // copy of obj+4 .. obj+0x23
    std::array<u8, 0x20> raw{};
    u32 Get32(u32 objOff) const;          // objOff is the offset from obj (0x04..0x20)
    void Set32(u32 objOff, u32 v);
    u8  Get8(u32 objOff) const;
    void Set8(u32 objOff, u8 v);
    u32 MasterId() const;
    u32 Level() const;
    void SetLevel(u32 lv);
    u32 ColorId() const;                  // 1..11, 0 = none
    void SetColorId(u32 c);
    u32 Limit() const;                    // limit-break stage 0..2 (+0x0E bits1-3)
    void SetLimit(u32 st);
};

// Colour unlock list of one jara kind: step i unlocks at Lv i+1.
struct JaraColors {
    u8  id[10] = {};
    u32 count = 0;
    int StepOf(u32 colorId) const;        // -1 = not in list
};
u32 LevelCapFor(u32 limitStage);           // 5 / 8 / 10
u32 LimitNeededFor(u32 level);             // smallest stage whose cap allows `level`

struct JaraSlot {
    u32 slot = 0;
    u32 obj = 0;                          // runtime VA of the element
    JaraRecord rec;
};

struct MasterRec {
    u32 addr = 0;
    u32 id = 0;
    u8  type = 0;                         // 0x0A weapon / 0x32 using
    u8  subType = 0;
    u32 index = 0;
};

class JaraAccess {
public:
    bool Refresh();                                       // re-resolve pointers, false if not in game
    bool ListOwned(std::vector<JaraSlot> &out) const;
    bool Read(u32 slot, JaraSlot &out) const;
    bool Write(const JaraSlot &s, const JaraRecord &base) const;   // writes bytes that differ from `base`, never the handle
    bool ListMaster(std::vector<MasterRec> &out) const;   // weapon + using tables from the live DB
    bool FindMaster(u32 id, MasterRec &out) const;
    bool ReadMasterRaw(const MasterRec &m, std::vector<u8> &out) const;
    bool ReadColors(u32 masterId, JaraColors &out) const;  // from master +0x30 / +0x34 (WEAPON only)
    u32  Inventory() const { return _inv; }
    u32  Db() const { return _db; }
    // For the debug notify: "cap pool use vt h" of one slot (raw reads, no checks)
    std::string Peek(u32 slot) const;
private:
    bool SlotInUse(u32 slot) const;
    u32 _inv = 0, _db = 0, _pool = 0, _cap = 0, _stride = 0, _bits = 0, _nbits = 0;
};

bool IsHeapPtr(u32 p);

} // namespace sw
