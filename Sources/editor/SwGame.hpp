// C++ / SwGame.hpp / CTRPF 3gx / Snack World (00040000001C1800) Update build
#pragma once

#include <3ds/types.h>

namespace sw {

// Build identity: Update exheader, .text size 0x6921A8. Every value below comes from that code.bin.
namespace build {
    constexpr u32 TextEnd          = 0x007921A8;
    constexpr u32 CheckAddr        = 0x007542A0;   // AddCountItem: push {r4-r10,lr} (not touched by item codes)
    constexpr u32 CheckValue       = 0xE92D47F0;
    constexpr u32 CheckAddr2       = 0x0075E9BC;   // CreateJara slot ctor: push {r4,r5,r6,lr}
    constexpr u32 CheckValue2      = 0xE92D4070;
}

// Globals (runtime VA). Each holds a manager; manager+0x10 is the object we use.
namespace glob {
    constexpr u32 Inventory = 0x00804CE0;          // [[G]+0x10] = Inventory
    constexpr u32 ItemDb    = 0x00804D98;          // [[G]+0x10] = item master DB
    constexpr u32 CharaParam = 0x00804D78;         // [[G]+0x10] = CHARA_PARAM table (lookup 0x3DCE6C -> 0x6E7D18)
    constexpr u32 CharaBase  = 0x00804D70;         // [[G]+0x10] = CHARA_BASE table  (lookup 0x3DD554 -> 0x6E4CEC)
    constexpr u32 ParamFind  = 0x006E7D18;         // (table, id, 0) -> record* or 0; read-only search
    constexpr u32 BaseFind   = 0x006E4CEC;
    // ジャラワザ → アクション（戦闘開始時 0x4ED9B0 → 0x4F17B8 → 0x6F2950 で読み、0x4F93E4 で登録）
    constexpr u32 TechDb     = 0x00804FC0;         // [[G]+0x10] = ITEM_TECHNIC table (lookup 0x46085C -> 0x6EEFE8)
    constexpr u32 TechFind   = 0x006EEFE8;         // (table, tech id, 0) -> rec; rec+4 = action id
    constexpr u32 ActGate    = 0x00804CA8;         // 0x4F6220 / 0x4E9D34 return 0 when [[G]] == 0
    constexpr u32 ActDb      = 0x00804FD0;         // [[G]+0x10] = action db (0x6E12B4)
    constexpr u32 ActFind    = 0x006EAC18;         // (db, action id) -> action rec (used by 0x4F6220)
    constexpr u32 ActSetFind = 0x006EAF30;         // (db, action id) -> set: +4 u32* ids, +8 u16 count (0x4E9D34)
}

// Inventory: category descriptor = inv + 4 + cat * 0x2C
namespace inv {
    constexpr u32 CatBase      = 0x04;
    constexpr u32 CatStride    = 0x2C;
    constexpr u32 PoolPtr      = 0x04;             // element pool base
    constexpr u32 OwnedCount   = 0x0C;
    constexpr u32 Capacity     = 0x14;             // u16
    constexpr u32 ElemStride   = 0x16;             // u16
    constexpr u32 BitsetWords  = 0x18;             // u32* (bit set = slot in use)
    constexpr u32 BitsetBits   = 0x1C;             // u32
    constexpr u32 CatJara      = 2;                // ITEM_WEAPON(0x0A) and ITEM_USING(0x32) land here
    constexpr u32 JaraCapacity = 0x168;
    constexpr u32 JaraStride   = 0x28;
}

// Jara instance in the category-2 pool (size 0x28). "holder" = obj + 4 = 0x20-byte save record.
namespace jara {
    constexpr u32 VTable     = 0x007E253C;         // set by ctor 0x75E9BC / loader 0x51756C
    constexpr u32 Handle     = 0x04;               // bits0-11 slot, 12-15 category (GetByHandle 0x1685FC), 17-31 serial
    constexpr u32 MasterId   = 0x08;               // hash id, key into item master DB
    constexpr u32 Flags0     = 0x0C;               // u8: bit0, bit1, bits2-6 level, bit7
    constexpr u32 LevelShift = 2;
    constexpr u32 LevelMask  = 0x1F;               // 5 bits; ctor writes 0x04 => level 1
    constexpr u32 ColorId    = 0x0D;               // u8 colour id 1..11 (AddItem 0x5205A4 writes master nibble[0])
    constexpr u32 Flags1     = 0x0E;               // u8: bit0 set on obtain, bits1-3 limit-break stage, bit4 set by AddItem arg
    constexpr u32 LimitShift = 1;
    constexpr u32 LimitMask  = 0x07;
    constexpr u32 Byte0F     = 0x0F;               // holder+0xB: from 0x464EC0 (reads the waza table), meaning open
    // Set when a jara is created (Inventory::AddItem 0x5203D4 -> 0x52051C..0x5206AC):
    //   obj+0x10 / obj+0x14 : 0x45F59C x2 -> weighted pick from skill table [master+0x24] (ITEM_SKILL_TABLE, p27)
    //   obj+0x1C            : 0x460C8C   -> 0x462240 mode 0 -> table [master+0x40] (ITEM_TECHNIC_TABLE p34, waza)
    //   obj+0x20            : 0x465C64   -> 0x462240 mode 1 -> table [master+0x44] (ITEM_TECHNIC_TABLE p35, jara break)
    //   obj+0x18            : not written at creation (shared-equipment slot, unused by jara as far as traced)
    constexpr u32 Omake1Off  = 0x10;
    constexpr u32 Omake2Off  = 0x14;
    constexpr u32 Slot18     = 0x18;
    constexpr u32 WazaOff    = 0x1C;
    constexpr u32 BreakOff   = 0x20;
    constexpr u32 RecordSize = 0x20;               // obj+4 .. obj+0x23
}

// Field mapping used by the editor (confirmed from the creation path above).
namespace map {
    constexpr u32 Omake1     = jara::Omake1Off;    // skill id  (omake.csv)
    constexpr u32 Omake2     = jara::Omake2Off;    // skill id  (omake.csv)
    constexpr u32 Waza       = jara::WazaOff;      // technic id (waza.csv)
    constexpr u32 JaraBreak  = jara::BreakOff;     // technic id (break.csv)
}

// Item master DB: per-kind table descriptor { u32 array; ...; s16 count @ +0x0E }
namespace db {
    struct Kind { u8 type; u32 tableOff; u32 stride; const char *name; };
    constexpr Kind Weapon  { 0x0A, 0x0C, 0x50, "ITEM_WEAPON" };
    constexpr Kind Using   { 0x32, 0x7C, 0x48, "ITEM_USING"  };
    constexpr u32 TableArray = 0x00;
    constexpr u32 TableCount = 0x0E;               // s16
    constexpr u32 RecId      = 0x00;               // u32 hash id
    constexpr u32 RecType    = 0x0C;               // u8 kind (0x0A / 0x32)
    constexpr u32 RecSubType = 0x0D;               // u8 (read by 0x676E8C; meaning unknown)
    constexpr u32 RecTransform = 0x4C;             // WEAPON only: ptr, non-null => transform jara
    constexpr u32 RecJaraType  = 0x0D;             // = cfg p5 (1 sword 2 axe 3 bow 4 staff 5 knife 6 spear 10 shield)
    constexpr u32 RecOmakeTbl  = 0x24;             // = cfg p27 hash (ITEM_SKILL_TABLE)
    constexpr u32 RecWazaTbl   = 0x40;             // = cfg p34 hash (ITEM_TECHNIC_TABLE, waza)
    constexpr u32 RecBreakTbl  = 0x44;             // = cfg p35 hash (ITEM_TECHNIC_TABLE, break)
    constexpr u32 RecColors    = 0x30;             // u32: colour id per unlock step, 4 bits each, step i (Lv i+1) = nibble i (0x6ED748)
    constexpr u32 RecColors2   = 0x34;             // u8 : steps 8 and 9 (low nibble, high nibble)
}

// Jara colour / level rules (code.bin): colour count 0x6ED700, level cap 0x67B7FC,
// check 0x5179C4 (save-load cleanup 0x51E7F8 resets a locked colour to step 0 via 0x51EA70).
namespace jcolor {
    constexpr u32 MaxSteps = 10;
    constexpr u32 LevelCap[3] = { 5, 8, 10 };      // by limit-break stage 0/1/2
}

// Snacks: same container type as the inventory, global 0x804CD0, category 6.
namespace snack {
    // GetByHandle 0x1685FC (38 of its 41 callers pass [[0x804CD0]+0x10]): category = handle bits 12-15,
    // cat 0-5 -> container + 4 + cat*0x2C, cat 6-11 -> container + 0x10C + (cat-6)*0x2C; slot must be < u16 +0x14,
    // its bit set in +0x18 (0x175CC8), element = [+0x04] + slot * u16 +0x16, and vfunc +0x88 must return the handle.
    constexpr u32 Global     = 0x00804CD0;         // [[G]+0x10] = container, snack descriptor = container + 0x10C
    constexpr u32 Category   = 6;
    constexpr u32 Capacity   = 320;               // 実測: desc+0x14 = 0x140 (game shows max 300), +0x0C = owned count
    constexpr u32 Stride     = 0x60;
    constexpr u32 VTable     = 0x007DEC2C;
    constexpr u32 Handle     = 0x04;               // bits0-11 slot, 12-15 category (GetByHandle 0x1685FC) (=6)
    constexpr u32 ParamId    = 0x08;               // CHARA_PARAM_INFO id (snack.csv param_id), not the snapedia id
    constexpr u32 LimitByte  = 0x0F;               // bits4-6 limit-break stage (0x04 -> 0x14 -> 0x24 observed)
    constexpr u32 LimitShift = 4;
    constexpr u32 LimitMask  = 0x07;
    constexpr u32 Kizuna     = 0x10;               // u16 bits0-9 = kizuna points, bits10-12 another counter (kept)
    constexpr u32 KizunaMask = 0x03FF;
    constexpr u32 PointsPerHalfHeart = 20;         // display /20 at 0x6D7770
    constexpr u32 KizunaCap[3] = { 120, 200, 280 };// 0x6D7730: hearts 3 / 5 / 7
    constexpr u32 RecordSize = 0x5C;               // obj+4 .. obj+0x5F
}

// Hooks that remember which list entry is under the cursor (JaraHook).
namespace hook {
    constexpr u32 ItemListVt   = 0x007DF4D0;       // ywCLoopMenuItem (object's vptr; first virtual at +0xC = 0x481E78)
    constexpr u32 HolderVt     = 0x007E1950;       // NOT the jara holder (BP 0x5AEF3C never hit on hardware)
    // Jara holder (ジャラホルダー) is driven by the menu script (seq/menu/jyara_holder_menu.xq); no C++ cursor hook.
    // 実測 2026-11-30 (RAM search, cursor 6 -> 1): script globals g4053 (cursor) / g4058 (handle) of that boot.
    // The globals block is heap-allocated (resolver 0x1456D8), so SwHook re-finds it by its ROM layout.
    constexpr u32 HolderCursorVar = 0x0C1C5928;    // u32 0..7 (0 drink, 1-3 / 5-7 jara, 4 colon)
    constexpr u32 HolderHandleVar = 0x0C1C5950;    // u32 handle of the jara under the cursor
    // おともスナック / ポケットスナック (same script variables for both, 実測 2026-11-30):
    // typed slots { u32 type, u32 value }: +0 type 1 / cursor, +8 type 2 / snack handle
    constexpr u32 PartyCursorTag  = 0x0C1B5560;    // u32 == 1
    constexpr u32 PartyCursorVar  = 0x0C1B5564;    // u32 cursor
    constexpr u32 PartyHandleTag  = 0x0C1B5568;    // u32 == 2
    constexpr u32 PartyHandleVar  = 0x0C1B556C;    // u32 handle of the snack under the cursor (e.g. 0x00AC60AB)
    constexpr u32 HolderHandleCopy = 0x0C19CFB4;   // same handle, heap copy that only holds it while the holder is open (要確認)
    // 編成（おとも / ポケット）: [[G]+0x10] obj, +0x08..+0x7F = 装備中のハンドル（0x449658 / 0x44A644 が操作）
    constexpr u32 FormationGlob = 0x00804CD8;
    constexpr u32 FormationFirst = 0x08;
    constexpr u32 FormationEnd   = 0x80;
    constexpr u32 PartyScanSpan  = 0x00200000;     // 実測アドレスがずれたとき、前後この範囲を探す
    constexpr u32 PartyListVt  = 0x007E1C08;       // list class with dispatcher 0x5C29EC (vtable+0x4C); item+4 = handle (ROM)
    constexpr u32 MemberVt     = 0x007DFEA0;       // ywCLoopMenuMember (実測 vptr 0x7DFEA0 on hardware; 3 zero words, first virtual at +0xC)
    constexpr u32 ScreenCount  = 0xCD4;            // u32 entries
    constexpr u32 ScreenItems  = 0xCD8;            // u32 item pointers, item+0 = handle
}

} // namespace sw
