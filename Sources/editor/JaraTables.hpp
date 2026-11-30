// C++ / JaraTables.hpp / CTRPF 3gx / Snack World — ID/name tables loaded from SD
#pragma once

#include <3ds/types.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace sw {

// One CSV line: id(hex),category,name,flags[,extra...]
// flags: free text; "unused" (or 没) marks unused/cut data so the UI can tag it.
struct TableEntry {
    u32 id = 0;
    std::string category;
    std::string name;
    std::string flags;
    std::vector<std::string> extra;    // raw extra columns (rarity, power, JP, buster ... as dumped)
    bool Unused() const;
};

class Table {
public:
    bool Load(const std::string &path);
    const TableEntry *Find(u32 id) const;
    std::vector<std::string> Categories() const;
    std::vector<const TableEntry *> InCategory(const std::string &cat) const;
    const std::vector<TableEntry> &All() const { return _rows; }
    bool Loaded() const { return _loaded; }
    std::string Label(u32 id) const;   // "name (ID)" or "ID未登録 (ID)"
private:
    std::vector<TableEntry> _rows;
    std::unordered_map<u32, size_t> _byId;
    bool _loaded = false;
};

struct JaraTables {
    Table jara, waza, jbreak, omake, snack;
    void LoadAll(const std::string &dir);
};

std::string Hex8(u32 v);

// Column positions in TableEntry::extra (= csv column - 4).
namespace col {
    // jara.csv
    constexpr int JRarity = 0, JPower = 1, JJp = 2, JBuster = 3, JType = 4, JYomi = 5, JSnap = 11, JRarIdx = 12,
                  JBrand = 13, JBrandName = 14, JIcon = 15;
    // waza.csv / break.csv
    constexpr int WYomi = 1, WIcon = 2;
    // snack.csv (category = group 人物/モンスター/ボス/図鑑外)
    constexpr int SBase = 0, SSnap = 1, STribe = 2, SRare = 3, SYomi = 4, SKind = 5;
}
int ExtraInt(const TableEntry *e, int i, int fallback = 0);
std::string ExtraStr(const TableEntry *e, int i);
std::string JaraDisplayName(const TableEntry *e);      // name without the " (type)" suffix

} // namespace sw
