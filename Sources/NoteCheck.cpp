// C++20 / Sources/NoteCheck.cpp / CTRPF 3gx (libctrpf 0.7.4) / Snack World
#include "NoteCheck.hpp"

#include "CTRPluginFrameworkImpl/Graphics/Font.hpp"
#include <3ds.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

namespace SW {
namespace NoteCheck {
using namespace CTRPluginFramework;

namespace {

constexpr const char *kLogFile = "note_check.txt";
// PluginMenu("...", 1, ...) = 説明文は下画面: TextBox IntRect(20, 46, 280, 124) → _border.size.x = 276 → 276 - 12
constexpr float kMaxWidthBottom = 264.f;
// 上画面のポップアップ（menuType 0）の場合: IntRect(40, 30, 320, 180) → 316 - 12
constexpr float kMaxWidthTop = 304.f;
constexpr u32 kMaxLines = 4096;

PluginMenu *sMenu = nullptr;
bool sFirstOpen = true;

// ---- CTRPF 0.7.4 TextBox.cpp の _GetWordWidth / CutWordWidth / _GetTextInfos と同じ手順 ----
u8 *WordWidth(u8 *str, float &width) {
    width = 0;
    if (!str || !*str) return nullptr;
    while (*str != '\n') {
        if (*str == 0x18) { str++; continue; }
        if (*str == 0x1B) { str += 4; continue; }
        const bool isSpace = *str == ' ';
        Glyph *g = Font::GetGlyph(str);
        if (g == nullptr) return nullptr;
        width += g->Width();
        if (isSpace) break;
    }
    return str;
}

u8 *CutWord(u8 *str, float &width, float maxWidth) {
    width = 0;
    if (!str || !*str) return nullptr;
    while (*str != '\n') {
        if (*str == 0x18) { str++; continue; }
        if (*str == 0x1B) { str += 4; continue; }
        const bool isSpace = *str == ' ';
        u8 *bak = str;
        Glyph *g = Font::GetGlyph(str);
        if (g == nullptr) return nullptr;
        width += g->Width();
        if (isSpace) break;
        if (width > maxWidth) { str = bak; break; }
    }
    return str;
}

// true = CTRPF なら同じ位置を改行位置として push し続ける（無限ループ）。stuck = その位置（先頭からのバイト数）
bool WrapLoops(const std::string &text, float maxWidth, u32 &lines, int &stuck) {
    u8 *base = const_cast<u8 *>(reinterpret_cast<const u8 *>(text.c_str()));
    u8 *str = base;
    u8 *prev = nullptr;
    bool havePrev = false;
    lines = 1;
    stuck = -1;
    if (str[0] == 0xEF && str[1] == 0xBB && str[2] == 0xBF) str += 3;
    while (*str == '\n') { ++lines; ++str; }

    while (str && *str) {
        if (*str == '\n') ++str;
        u8 *s = str;
        float line = 0.f;
        while (line < maxWidth && s != nullptr) {
            str = s;
            float w;
            s = WordWidth(s, w);
            if (w > maxWidth) { str = CutWord(str, w, maxWidth); break; }
            line += w;
            if (s == nullptr) {
                if (line >= maxWidth) ++lines;
                return false;
            }
            if (*s == '\n' && line < maxWidth) { str = s; break; }
            if (line >= maxWidth) break;
        }
        ++lines;
        if ((havePrev && str == prev) || lines > kMaxLines) {
            stuck = str ? static_cast<int>(str - base) : -1;
            return true;
        }
        prev = str;
        havePrev = true;
    }
    return false;
}

// ---- ログ ----
void Add(std::string &out, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void Add(std::string &out, const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) out.append(buf, n < (int)sizeof(buf) ? n : (int)sizeof(buf) - 1);
}

// 文字ごとに: 位置、コードポイント、Glyph のアドレス、実行時の xOffset / xAdvance / Width、フォント本来の値
void DumpGlyphs(std::string &out, const std::string &text) {
    const u8 *p = reinterpret_cast<const u8 *>(text.c_str());
    const u8 *base = p;
    while (*p) {
        u32 code = 0;
        const ssize_t n = decode_utf8(&code, p);
        if (n <= 0) {
            Add(out, "  +%3d  byte %02X (UTF-8 decode failed)\n", (int)(p - base), *p);
            ++p;
            continue;
        }
        u8 *q = const_cast<u8 *>(p);
        Glyph *g = Font::GetGlyph(q);
        const int idx = fontGlyphIndexFromCodePoint(nullptr, code);
        charWidthInfo_s *cwi = idx != 0xFFFF ? fontGetCharWidthInfo(nullptr, idx) : nullptr;
        const float expect = cwi ? std::round(0.5f * cwi->left) + std::round(0.5f * cwi->charWidth) : -1.f;
        if (g)
            Add(out, "  +%3d  U+%04lX  idx=%d  glyph=%08lX  xOff=%g xAdv=%g W=%g  font: left=%d cw=%u -> %g%s\n",
                (int)(p - base), (unsigned long)code, idx, (unsigned long)reinterpret_cast<u32>(g), g->xOffset,
                g->xAdvance, g->Width(), cwi ? cwi->left : 0, cwi ? cwi->charWidth : 0u, expect,
                (cwi && g->Width() != expect) ? "  <-- MISMATCH" : "");
        else
            Add(out, "  +%3d  U+%04lX  idx=%d  glyph=NULL\n", (int)(p - base), (unsigned long)code, idx);
        p += n;
    }
}

void DumpBytes(std::string &out, const std::string &text) {
    Add(out, "  size=%u capacity=%u data=%08lX\n  bytes:", (unsigned)text.size(), (unsigned)text.capacity(),
        (unsigned long)reinterpret_cast<u32>(text.data()));
    for (size_t i = 0; i < text.size() && i < 256; ++i) Add(out, "%s%02X", (i % 32) ? " " : "\n    ", (u8)text[i]);
    out += "\n";
}

void Collect(MenuFolder *f, std::vector<MenuEntry *> &out) {
    for (MenuEntry *e : f->GetEntryList()) out.push_back(e);
    for (MenuFolder *sub : f->GetFolderList()) Collect(sub, out);
}

void WriteLog(const std::string &text, bool truncate) {
    File f;
    if (File::Open(f, kLogFile, File::RWC | (truncate ? File::TRUNCATE : File::APPEND)) != 0) return;
    f.Write(text.data(), text.size());
    f.Flush();
    f.Close();
}

bool OnOpening() {
    if (sMenu == nullptr) return true;
    std::vector<MenuEntry *> entries;
    for (MenuEntry *e : sMenu->GetEntryList()) entries.push_back(e);
    for (MenuFolder *f : sMenu->GetFolderList()) Collect(f, entries);

    std::string out;
    if (sFirstOpen) {
        Add(out, "note_check  build=%s  entries=%u  maxWidth bottom=%g top=%g\n", PLUGIN_VERSION,
            (unsigned)entries.size(), kMaxWidthBottom, kMaxWidthTop);
        out += "reference glyphs (個 数 額 値 の):\n";
        DumpGlyphs(out, "個数額値の");
    }

    u32 found = 0;
    for (MenuEntry *e : entries) {
        std::string &note = e->Note();
        if (note.empty()) continue;
        u32 linesB = 0, linesT = 0;
        int stuckB = -1, stuckT = -1;
        const bool loopB = WrapLoops(note, kMaxWidthBottom, linesB, stuckB);
        const bool loopT = WrapLoops(note, kMaxWidthTop, linesT, stuckT);
        if (!loopB && !loopT) continue;
        ++found;
        Add(out, "\nLOOP  entry=\"%s\"  bottom: %s (stuck at +%d)  top: %s (stuck at +%d)\n", e->Name().c_str(),
            loopB ? "LOOP" : "ok", stuckB, loopT ? "LOOP" : "ok", stuckT);
        DumpBytes(out, note);
        DumpGlyphs(out, note);
        note = "note disabled: wrap loop (note_check.txt)";   // ASCII の短い文なら折り返しは 1 行で終わる
        e->RefreshNote();
    }
    if (sFirstOpen) Add(out, "\nnotes with a wrap loop: %u\n", (unsigned)found);

    if (sFirstOpen || found) WriteLog(out, sFirstOpen);
    if (found) OSD::Notify("Note wrap loop found -> note_check.txt", Color::Orange);
    sFirstOpen = false;
    return true;
}

} // namespace

void Install(PluginMenu &menu) {
    sMenu = &menu;
    menu.OnOpening = OnOpening;
}

} // namespace NoteCheck
} // namespace SW
