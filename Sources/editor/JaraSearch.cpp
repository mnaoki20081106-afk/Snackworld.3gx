// C++ / JaraSearch.cpp / CTRPF 3gx / Snack World
#include "JaraSearch.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>

using namespace CTRPluginFramework;

namespace sw {

namespace {

bool DefaultInput(const std::string &title, std::string &out)
{
    Keyboard k(title);
    std::string s = out;
    if (k.Open(s, out) < 0) return false;
    out = s;
    return true;
}

TextInputFn g_input = DefaultInput;

// Minimal UTF-8 decode/encode (BMP is enough for game text).
bool NextCp(const std::string &s, size_t &i, u32 &cp)
{
    if (i >= s.size()) return false;
    const u8 c = (u8)s[i];
    int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    if (i + n > s.size()) n = 1;
    cp = n == 1 ? c : n == 2 ? (c & 0x1F) : n == 3 ? (c & 0x0F) : (c & 0x07);
    for (int k = 1; k < n; ++k) cp = (cp << 6) | ((u8)s[i + k] & 0x3F);
    i += n;
    return true;
}

void PutCp(std::string &o, u32 cp)
{
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}

std::vector<std::string> Words(const std::string &q)
{
    std::vector<std::string> w;
    std::string cur;
    size_t i = 0; u32 cp;
    while (NextCp(q, i, cp)) {
        if (cp == 0x20 || cp == 0x3000) { if (!cur.empty()) { w.push_back(FoldForSearch(cur)); cur.clear(); } }
        else PutCp(cur, cp);
    }
    if (!cur.empty()) w.push_back(FoldForSearch(cur));
    return w;
}

} // namespace

void SetTextInput(TextInputFn fn) { g_input = fn ? fn : DefaultInput; }
bool InputText(const std::string &title, std::string &out) { return g_input(title, out); }

std::string FoldForSearch(const std::string &s)
{
    std::string o;
    o.reserve(s.size());
    size_t i = 0; u32 cp;
    while (NextCp(s, i, cp)) {
        if (cp == 0x20 || cp == 0x3000) continue;
        if (cp >= 0xFF01 && cp <= 0xFF5E) cp -= 0xFEE0;          // full-width ASCII
        if (cp >= 'A' && cp <= 'Z') cp += 0x20;
        if (cp >= 0x30A1 && cp <= 0x30F6) cp -= 0x60;             // katakana -> hiragana
        PutCp(o, cp);
    }
    return o;
}

int PickWithSearch(const std::string &title, size_t count, const std::function<std::string(size_t)> &label,
                   const std::function<std::string(size_t)> &haystack)
{
    std::string query;
    std::vector<u16> view;            // filtered indices; empty + !filtered = all
    bool filtered = false;
    size_t page = 0;
    auto viewSize = [&]() { return filtered ? view.size() : count; };
    auto viewAt = [&](size_t i) { return filtered ? (size_t)view[i] : i; };

    for (;;) {
        const size_t n = viewSize();
        const size_t pages = n ? (n + kPickPage - 1) / kPickPage : 1;
        if (page >= pages) page = pages - 1;
        const size_t from = page * kPickPage, to = std::min(n, from + (size_t)kPickPage);

        std::vector<std::string> rows;
        rows.reserve(to - from + 4);
        rows.push_back((query.empty() ? std::string("[検索]") : "[検索] \"" + query + "\"")
                       + "  (" + std::to_string(n) + "件" + (pages > 1 ? "  " + std::to_string(page + 1) + "/" + std::to_string(pages) : "") + ")");
        const bool hasPrev = page > 0, hasNext = page + 1 < pages;
        if (hasPrev) rows.push_back("▲ 前のページ");
        for (size_t i = from; i < to; ++i) rows.push_back(label(viewAt(i)));
        if (hasNext) rows.push_back("▼ 次のページ");
        if (n == 0) rows.push_back("(該当なし)");

        int r;
        {
            Keyboard k(title, rows);
            r = k.Open();
        }
        if (r < 0) {
            if (filtered) {                             // B on a filtered list clears the filter first
                query.clear(); filtered = false; std::vector<u16>().swap(view); page = 0;
                continue;
            }
            return -1;
        }
        if (r == 0) {
            std::string q = query;
            if (!InputText(title + "\n検索 (名前・よみ・ID・カテゴリ、スペース区切りで AND)", q)) continue;
            query = q;
            page = 0;
            const std::vector<std::string> ws = Words(query);
            std::vector<u16>().swap(view);
            filtered = !ws.empty();
            if (!filtered) continue;
            for (size_t i = 0; i < count && i < 0xFFFF; ++i) {
                const std::string hay = FoldForSearch(label(i) + " " + haystack(i));
                bool ok = true;
                for (const std::string &w : ws) if (hay.find(w) == std::string::npos) { ok = false; break; }
                if (ok) view.push_back((u16)i);
            }
            continue;
        }
        size_t k = (size_t)r - 1;
        if (hasPrev) { if (k == 0) { --page; continue; } --k; }
        if (from + k < to) return (int)viewAt(from + k);
        if (hasNext && from + k == to) { ++page; continue; }
    }
}

int PickWithSearch(const std::string &title, const std::vector<PickItem> &items)
{
    return PickWithSearch(title, items.size(), [&](size_t i) { return items[i].label; },
                          [&](size_t i) { return items[i].haystack; });
}

} // namespace sw
