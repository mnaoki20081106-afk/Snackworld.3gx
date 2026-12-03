// C++ / JaraTables.hpp / CTRPF 3gx / Snack World — ID/name tables loaded from SD
#pragma once

#include <3ds/types.h>
#include <string>
#include <string_view>
#include <vector>

namespace sw {

// A CSV field: points into the table's own copy of the file (NUL-terminated there), no allocation per field.
struct Str : std::string_view {
    Str() = default;
    Str(const char *s) : std::string_view(s) {}
    Str(const char *s, size_t n) : std::string_view(s, n) {}
    Str(std::string_view v) : std::string_view(v) {}
    operator std::string() const { return std::string(data() ? data() : "", size()); }
    const char *c_str() const { return data() ? data() : ""; }   // fields are terminated inside the table buffer
};
inline std::string operator+(const std::string &a, Str b) { std::string r(a); r.append(b.data() ? b.data() : "", b.size()); return r; }
inline std::string operator+(Str a, const std::string &b) { std::string r(a); r += b; return r; }
inline std::string operator+(Str a, const char *b) { std::string r(a); r += b; return r; }
inline std::string operator+(const char *a, Str b) { return std::string(a) + b; }

struct StrSpan {
    const Str *p = nullptr;
    u32 n = 0;
    size_t size() const { return n; }
    bool empty() const { return n == 0; }
    const Str &operator[](size_t i) const { return p[i]; }
    const Str *begin() const { return p; }
    const Str *end() const { return p + n; }
};

// One CSV line: id(hex),category,name,flags[,extra...]
// flags: free text; "unused" (or 没) marks unused/cut data so the UI can tag it.
struct TableEntry {
    u32 id = 0;
    Str category;
    Str name;
    Str flags;
    StrSpan extra;                     // raw extra columns (rarity, power, JP, buster ... as dumped)
    bool Unused() const;
};

// Lazy: SetSource only remembers the file; it is read the first time anything asks the table (Find, All, Loaded ...).
// The jara editor never touches snack.csv / chara_waza.csv and the snack editor never touches omake.csv / jara.csv,
// so those stay unread.
class Table {
public:
    bool Load(const std::string &path);
    void SetSource(const std::string &path) { _path = path; _tried = false; }
    const TableEntry *Find(u32 id) const;
    std::vector<std::string> Categories() const;
    std::vector<const TableEntry *> InCategory(const std::string &cat) const;
    const std::vector<TableEntry> &All() const { Ensure(); return _rows; }
    bool Loaded() const { Ensure(); return _loaded; }
    std::string Label(u32 id) const;   // "name (ID)" or "ID未登録 (ID)"
private:
    void Ensure() const;
    std::string _path;
    mutable bool _tried = true;                // nothing to read until SetSource
    mutable std::string _blob;                 // the file, fields cut in place with '\0'
    mutable std::vector<Str> _cells;           // all extra columns, rows point into this
    mutable std::vector<TableEntry> _rows;
    mutable std::vector<std::pair<u32, u32>> _byId;   // (id, row) sorted by id; first row wins
    mutable bool _loaded = false;
};

struct JaraTables {
    Table jara, waza, jbreak, omake, snack;
    Table charaWaza;                  // chara_waza.csv: param id -> technic ids the character uses (extra columns)
    // items.csv（全アイテムの ID → 名前）は表として持たない。JaraEditor.cpp の ItemNameFromCsv が 1 行ずつ読む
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
