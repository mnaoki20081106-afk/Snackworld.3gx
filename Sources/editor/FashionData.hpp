// C++ / FashionData.hpp / CTRPF 3gx / Snack World Update build — 防具（あたま / からだ / アクセサリー）の所持品
#pragma once

#include "JaraData.hpp"

namespace sw {

namespace fashion {
    constexpr u32 CatHead = 3, CatBody = 4, CatAccessory = 5;   // 所持品の分類（ハンドルの bit12-16）
    constexpr u32 CatFirst = CatHead, CatLast = CatAccessory;
    constexpr u32 MaxLevel = 5;                                  // 0x67B7FC: 0x14 / 0x1E / 0x28 は 5
    inline bool IsCat(u32 c) { return c >= CatFirst && c <= CatLast; }
    inline u32 CatOf(u32 handle) { return (handle >> 12) & 0x1F; }
    inline u32 CatOfType(u32 type) { return type == 0x14 ? CatHead : type == 0x1E ? CatBody : type == 0x28 ? CatAccessory : 0; }
}

// 1 件の中身はジャラと同じ並び: +4 ハンドル、+8 マスターID、+0xC bit2-6 レベル、+0xD 色
struct FashionSlot {
    u32 obj = 0, handle = 0, id = 0;
    u8 flags = 0, color = 0;
    u32 Cat() const { return fashion::CatOf(handle); }
    u32 Slot() const { return handle & 0xFFF; }
    u32 Level() const { return (flags >> 2) & 0x1F; }
    void SetLevel(u32 lv) { flags = (u8)((flags & ~0x7C) | ((lv & 0x1F) << 2)); }
    bool Same(const FashionSlot &o) const { return id == o.id && flags == o.flags && color == o.color; }
};

class FashionAccess {
public:
    bool Refresh();
    bool Read(u32 cat, u32 slot, FashionSlot &out) const;
    bool ReadHandle(u32 handle, FashionSlot &out) const;               // 連番まで一致した時だけ
    bool ListOwned(std::vector<FashionSlot> &out) const;               // 3 つの分類全部
    bool Write(const FashionSlot &s, const FashionSlot &base) const;   // base と違う所だけ書く
    bool ListMaster(std::vector<MasterRec> &out) const;
    bool FindMaster(u32 id, MasterRec &out) const;
    bool ReadColors(u32 id, JaraColors &out) const;                    // テーマカラー（防具 5 段階、アクセサリー 1 つ）
    u32 Inventory() const { return _inv; }
private:
    u32 _inv = 0, _db = 0;
};

// まだ解放されていない色は、ゲームがロード時に 1 つ目の色へ戻す（0x5179C4）。レベルを下げた時に先に合わせる
void FixColor(FashionSlot &s, const JaraColors &cols);

} // namespace sw
