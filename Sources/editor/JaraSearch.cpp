// C++ / JaraSearch.cpp / CTRPF 3gx / Snack World
#include "JaraSearch.hpp"
#include <CTRPluginFramework.hpp>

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

int PickWithSearch(const std::string &title, const std::vector<PickItem> &items)
{
    std::string query;
    std::vector<int> view(items.size());
    for (size_t i = 0; i < items.size(); ++i) view[i] = (int)i;

    for (;;) {
        std::vector<std::string> rows;
        rows.push_back(query.empty() ? "[検索]" : "[検索] \"" + query + "\"  (" + std::to_string(view.size()) + "件)");
        for (int idx : view) rows.push_back(items[idx].label);
        if (view.empty()) rows.push_back("(該当なし)");

        Keyboard k(title, rows);
        const int r = k.Open();
        if (r < 0) {
            if (!query.empty()) {                       // B on a filtered list clears the filter first
                query.clear();
                view.resize(items.size());
                for (size_t i = 0; i < items.size(); ++i) view[i] = (int)i;
                continue;
            }
            return -1;
        }
        if (r == 0) {
            std::string q = query;
            if (!InputText(title + "\n検索 (名前・よみ・ID・カテゴリ、スペース区切りで AND)", q)) continue;
            query = q;
            view.clear();
            const std::vector<std::string> ws = Words(query);
            for (size_t i = 0; i < items.size(); ++i) {
                const std::string hay = FoldForSearch(items[i].label + " " + items[i].haystack);
                bool ok = true;
                for (const std::string &w : ws) if (hay.find(w) == std::string::npos) { ok = false; break; }
                if (ok) view.push_back((int)i);
            }
            continue;
        }
        if ((size_t)(r - 1) < view.size()) return view[r - 1];
    }
}

} // namespace sw
