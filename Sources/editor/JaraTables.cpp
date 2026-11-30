// C++ / JaraTables.cpp / CTRPF 3gx / Snack World
#include "JaraTables.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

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

static std::vector<std::string> SplitCsv(const std::string &line)
{
    std::vector<std::string> out;
    std::string cur;
    bool q = false;
    for (size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (q) {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
            else if (c == '"') q = false;
            else cur += c;
        } else if (c == '"') q = true;
        else if (c == ',') { out.push_back(cur); cur.clear(); }
        else if (c != '\r') cur += c;
    }
    out.push_back(cur);
    return out;
}

bool Table::Load(const std::string &path)
{
    _rows.clear();
    _loaded = false;
    File f;
    if (File::Open(f, path, File::READ) != 0) return false;
    const u64 size = f.GetSize();
    if (size == 0 || size > 4 * 1024 * 1024) { f.Close(); return false; }
    std::string data((size_t)size, '\0');
    const int rc = f.Read(&data[0], (u32)size);
    f.Close();
    if (rc != 0) return false;
    if (data.size() >= 3 && (u8)data[0] == 0xEF && (u8)data[1] == 0xBB && (u8)data[2] == 0xBF) data.erase(0, 3);

    size_t pos = 0;
    while (pos < data.size()) {
        size_t nl = data.find('\n', pos);
        if (nl == std::string::npos) nl = data.size();
        std::string line = data.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> c = SplitCsv(line);
        if (c.size() < 3 || c[0].empty()) continue;
        char *end = nullptr;
        const unsigned long id = std::strtoul(c[0].c_str(), &end, 16);
        if (end == c[0].c_str()) continue;                 // header line or garbage
        TableEntry e;
        e.id = (u32)id;
        e.category = c[1];
        e.name = c[2];
        if (c.size() > 3) e.flags = c[3];
        for (size_t i = 4; i < c.size(); ++i) e.extra.push_back(c[i]);
        _rows.push_back(std::move(e));
    }
    _byId.clear();
    for (size_t i = 0; i < _rows.size(); ++i) _byId.emplace(_rows[i].id, i);   // first row wins
    _loaded = !_rows.empty();
    return _loaded;
}

const TableEntry *Table::Find(u32 id) const
{
    auto it = _byId.find(id);
    return it == _byId.end() ? nullptr : &_rows[it->second];
}

std::vector<std::string> Table::Categories() const
{
    std::vector<std::string> cats;
    for (const TableEntry &e : _rows)
        if (std::find(cats.begin(), cats.end(), e.category) == cats.end()) cats.push_back(e.category);
    return cats;
}

std::vector<const TableEntry *> Table::InCategory(const std::string &cat) const
{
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
        return e->name.substr(0, e->name.size() - suffix.size());
    return e->name;
}

void JaraTables::LoadAll(const std::string &dir)
{
    jara.Load(dir + "jara.csv");
    waza.Load(dir + "waza.csv");
    jbreak.Load(dir + "break.csv");
    omake.Load(dir + "omake.csv");
    snack.Load(dir + "snack.csv");
}

} // namespace sw
