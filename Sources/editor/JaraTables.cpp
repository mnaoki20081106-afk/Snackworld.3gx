// C++ / JaraTables.cpp / CTRPF 3gx / Snack World
#include "JaraTables.hpp"
#include "HeapRoom.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using CTRPluginFramework::File;

namespace sw {

std::string Hex8(u32 v)
{
    char b[9];
    std::snprintf(b, sizeof b, "%08lX", (unsigned long)v);
    return b;
}

bool TableEntry::Unused() const
{
    return flags.find("unused") != std::string::npos || flags.find("\xE6\xB2\xA1") != std::string::npos; // 没
}

// Cuts one CSV line in place: unquotes into the same buffer and ends every field with '\0'.
// [beg, end) is the line without the newline. Returns the fields.
static void CutFields(char *beg, char *end, std::vector<Str> &out)
{
    out.clear();
    char *r = beg, *w = beg, *fieldStart = beg;
    bool q = false;
    for (; r < end; ++r) {
        const char c = *r;
        if (q) {
            if (c == '"' && r + 1 < end && r[1] == '"') { *w++ = '"'; ++r; }
            else if (c == '"') q = false;
            else *w++ = c;
        } else if (c == '"') q = true;
        else if (c == ',') { *w = '\0'; out.emplace_back(fieldStart, (size_t)(w - fieldStart)); fieldStart = ++w; }
        else if (c != '\r') *w++ = c;
    }
    *w = '\0';                       // w <= end, and *end was the '\n' (or the terminator) of this line
    out.emplace_back(fieldStart, (size_t)(w - fieldStart));
}

void Table::Ensure() const
{
    if (_tried) return;
    _tried = true;
    const_cast<Table *>(this)->Load(_path);
}

bool Table::Load(const std::string &path)
{
    _tried = true;
    _rows.clear(); _cells.clear(); _byId.clear(); _blob.clear();
    _loaded = false;
    File f;
    if (File::Open(f, path, File::READ) != 0) return false;
    const u64 size = f.GetSize();
    if (size == 0 || size > 4 * 1024 * 1024) { f.Close(); return false; }
    // file + rows + cells + id index + sort buffer: under 2x the file for every table here (waza.csv 116 KB -> ~200 KB)
    // 空きが足りないときは読まない。次に使うときにもう一度試す（一度失敗したまま表が無いことにしない）
    if (!HeapRoom((size_t)size * 2 + 16 * 1024)) { f.Close(); _tried = false; return false; }
    _blob.reserve((size_t)size + 1);
    _blob.assign((size_t)size, '\0');
    const int rc = f.Read(&_blob[0], (u32)size);
    f.Close();
    if (rc != 0) { std::string().swap(_blob); return false; }
    if (_blob.back() != '\n') _blob.push_back('\n');   // every line ends in '\n' (room reserved: no reallocation)

    // exact sizes first, so nothing is reallocated (the heap is small)
    // cells = columns after the 4th (id,category,name,flags), counted per line (an upper bound: quoted commas count too)
    size_t lines = 1, cells = 0, lineCommas = 0;
    for (char c : _blob) {
        if (c == ',') ++lineCommas;
        else if (c == '\n') { ++lines; cells += lineCommas > 3 ? lineCommas - 3 : 0; lineCommas = 0; }
    }
    cells += lineCommas > 3 ? lineCommas - 3 : 0;
    _rows.reserve(lines);
    _cells.reserve(cells);

    char *p = &_blob[0], *const stop = p + _blob.size();
    if (_blob.size() >= 3 && (u8)p[0] == 0xEF && (u8)p[1] == 0xBB && (u8)p[2] == 0xBF) p += 3;
    std::vector<Str> c;
    c.reserve(32);
    while (p < stop) {
        char *nl = static_cast<char *>(std::memchr(p, '\n', (size_t)(stop - p)));
        char *e = nl ? nl : stop;
        char *const line = p;
        p = nl ? nl + 1 : stop;
        if (e == line || *line == '#' || *line == '\r') continue;
        CutFields(line, e, c);
        if (c.size() < 3 || c[0].empty()) continue;
        char *endp = nullptr;
        const unsigned long id = std::strtoul(c[0].c_str(), &endp, 16);
        if (endp == c[0].c_str()) continue;               // header line or garbage
        if (_cells.size() + (c.size() > 4 ? c.size() - 4 : 0) > _cells.capacity()) break;   // keeps row pointers valid
        TableEntry t;
        t.id = (u32)id;
        t.category = c[1];
        t.name = c[2];
        if (c.size() > 3) t.flags = c[3];
        t.extra.p = _cells.data() + _cells.size();
        for (size_t i = 4; i < c.size(); ++i) _cells.push_back(c[i]);
        t.extra.n = (u32)(c.size() > 4 ? c.size() - 4 : 0);
        _rows.push_back(t);
    }
    _byId.reserve(_rows.size());
    for (size_t i = 0; i < _rows.size(); ++i) _byId.emplace_back(_rows[i].id, (u32)i);
    std::stable_sort(_byId.begin(), _byId.end(), [](const std::pair<u32, u32> &x, const std::pair<u32, u32> &y) { return x.first < y.first; });
    _loaded = !_rows.empty();
    return _loaded;
}

const TableEntry *Table::Find(u32 id) const
{
    Ensure();
    auto it = std::lower_bound(_byId.begin(), _byId.end(), id, [](const std::pair<u32, u32> &x, u32 v) { return x.first < v; });
    return (it == _byId.end() || it->first != id) ? nullptr : &_rows[it->second];
}

std::vector<std::string> Table::Categories() const
{
    Ensure();
    std::vector<std::string> cats;
    for (const TableEntry &e : _rows)
        if (std::find(cats.begin(), cats.end(), e.category) == cats.end()) cats.push_back(e.category);
    return cats;
}

std::vector<const TableEntry *> Table::InCategory(const std::string &cat) const
{
    Ensure();
    std::vector<const TableEntry *> v;
    for (const TableEntry &e : _rows) if (e.category == cat) v.push_back(&e);
    return v;
}

std::string Table::Label(u32 id) const
{
    if (id == 0) return "(なし) (00000000)";
    const TableEntry *e = Find(id);
    std::string s = e ? e->name : std::string("未登録");
    if (e && e->Unused()) s += " [没]";
    if (e && e->flags.find("DLC") != std::string::npos) s += " [DLC]";
    return s + " (" + Hex8(id) + ")";
}

int ExtraInt(const TableEntry *e, int i, int fallback)
{
    if (!e || i < 0 || (size_t)i >= e->extra.size() || e->extra[i].empty()) return fallback;
    char *end = nullptr;
    const long v = std::strtol(e->extra[i].c_str(), &end, 10);
    return end == e->extra[i].c_str() ? fallback : (int)v;
}

std::string ExtraStr(const TableEntry *e, int i)
{
    return (e && i >= 0 && (size_t)i < e->extra.size()) ? e->extra[i] : std::string();
}

std::string JaraDisplayName(const TableEntry *e)
{
    if (!e) return "未登録";
    const std::string suffix = " (" + ExtraStr(e, col::JType) + ")";
    if (e->name.size() > suffix.size() && e->name.compare(e->name.size() - suffix.size(), suffix.size(), suffix) == 0)
        return std::string(e->name.substr(0, e->name.size() - suffix.size()));
    return e->name;
}

void JaraTables::LoadAll(const std::string &dir)
{
    // read on first use (Table::Ensure)
    jara.SetSource(dir + "jara.csv");
    waza.SetSource(dir + "waza.csv");
    jbreak.SetSource(dir + "break.csv");
    omake.SetSource(dir + "omake.csv");
    snack.SetSource(dir + "snack.csv");
    charaWaza.SetSource(dir + "chara_waza.csv");
}

} // namespace sw
