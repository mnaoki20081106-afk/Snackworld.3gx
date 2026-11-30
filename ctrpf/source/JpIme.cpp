#include "JpIme.hpp"

#include <algorithm>
#include <cstring>

namespace JpIme {

U32 Decode(const std::string &s) {
    U32 out;
    size_t i = 0, n = s.size();
    while (i < n) {
        unsigned char c = s[i];
        char32_t cp;
        int len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; len = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; len = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; len = 4; }
        else { i++; continue; } // 壊れたバイトは飛ばす
        if (i + len > n)
            break;
        for (int k = 1; k < len; k++)
            cp = (cp << 6) | (s[i + k] & 0x3F);
        out.push_back(cp);
        i += len;
    }
    return out;
}

std::string Encode(char32_t c) {
    std::string o;
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 0x3F)); }
    else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 0x3F)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    return o;
}

std::string Encode(const U32 &s) {
    std::string o;
    for (char32_t c : s)
        o += Encode(c);
    return o;
}

bool IsHiragana(char32_t c) { return c >= 0x3041 && c <= 0x3096; }
bool IsKatakana(char32_t c) { return c >= 0x30A1 && c <= 0x30F6; }
bool IsKana(char32_t c) { return IsHiragana(c) || IsKatakana(c) || c == 0x30FC; }
char32_t ToHira(char32_t c) { return IsKatakana(c) && c <= 0x30F6 ? c - 0x60 : c; }
char32_t ToKata(char32_t c) { return IsHiragana(c) ? c + 0x60 : c; }

U32 ToHira(const U32 &s) {
    U32 o = s;
    for (char32_t &c : o) c = ToHira(c);
    return o;
}

U32 ToKata(const U32 &s) {
    U32 o = s;
    for (char32_t &c : o) c = ToKata(c);
    return o;
}

// ひらがなの組（a, b）。a <-> b を切り替える
static char32_t Swap(char32_t c, const char32_t (*pairs)[2], size_t n) {
    bool kata = IsKatakana(c);
    char32_t h = ToHira(c);
    for (size_t i = 0; i < n; i++) {
        char32_t r = 0;
        if (pairs[i][0] == h) r = pairs[i][1];
        else if (pairs[i][1] == h) r = pairs[i][0];
        if (r)
            return kata ? ToKata(r) : r;
    }
    return 0;
}

char32_t ToggleDakuten(char32_t c) {
    static const char32_t p[][2] = {
        {U'か', U'が'}, {U'き', U'ぎ'}, {U'く', U'ぐ'}, {U'け', U'げ'}, {U'こ', U'ご'},
        {U'さ', U'ざ'}, {U'し', U'じ'}, {U'す', U'ず'}, {U'せ', U'ぜ'}, {U'そ', U'ぞ'},
        {U'た', U'だ'}, {U'ち', U'ぢ'}, {U'つ', U'づ'}, {U'て', U'で'}, {U'と', U'ど'},
        {U'は', U'ば'}, {U'ひ', U'び'}, {U'ふ', U'ぶ'}, {U'へ', U'べ'}, {U'ほ', U'ぼ'},
        {U'う', U'ゔ'}, {U'ぱ', U'ば'}, {U'ぴ', U'び'}, {U'ぷ', U'ぶ'}, {U'ぺ', U'べ'}, {U'ぽ', U'ぼ'},
    };
    // ぱ → ば（半濁点から濁点へ）は片方向
    char32_t h = ToHira(c);
    if (h == U'ぱ' || h == U'ぴ' || h == U'ぷ' || h == U'ぺ' || h == U'ぽ') {
        char32_t r = h - 1;
        return IsKatakana(c) ? ToKata(r) : r;
    }
    return Swap(c, p, 21);
}

char32_t ToggleHandakuten(char32_t c) {
    char32_t h = ToHira(c);
    char32_t r = 0;
    // は行: は(0x306F) ば(+1) ぱ(+2)、3文字おき。は/ば → ぱ、ぱ → は
    if (h >= U'は' && h <= U'ぽ') {
        int k = (h - U'は') % 3;
        char32_t base = h - k;
        r = (k == 2) ? base : base + 2;
    }
    if (!r)
        return 0;
    return IsKatakana(c) ? ToKata(r) : r;
}

char32_t ToggleSmall(char32_t c) {
    static const char32_t p[][2] = {
        {U'あ', U'ぁ'}, {U'い', U'ぃ'}, {U'う', U'ぅ'}, {U'え', U'ぇ'}, {U'お', U'ぉ'},
        {U'つ', U'っ'}, {U'や', U'ゃ'}, {U'ゆ', U'ゅ'}, {U'よ', U'ょ'}, {U'わ', U'ゎ'},
        {U'か', U'ゕ'}, {U'け', U'ゖ'},
    };
    return Swap(c, p, sizeof(p) / sizeof(p[0]));
}

// ---------------------------------------------------------------------------
// 辞書
// ---------------------------------------------------------------------------
static const unsigned kChunk = 512;

// off 以降の最初の行頭（off == 0 なら 0）。無ければ size
static unsigned LineStart(Reader &r, unsigned off, unsigned size) {
    if (off == 0)
        return 0;
    char buf[kChunk];
    unsigned pos = off - 1;
    while (pos < size) {
        unsigned n = r.ReadAt(pos, buf, kChunk);
        if (n == 0)
            break;
        for (unsigned i = 0; i < n; i++)
            if (buf[i] == '\n')
                return pos + i + 1;
        pos += n;
    }
    return size;
}

// start からの1行（改行は含まない）。end は次の行頭
static std::string ReadLine(Reader &r, unsigned start, unsigned size, unsigned &end) {
    std::string line;
    char buf[kChunk];
    unsigned pos = start;
    while (pos < size) {
        unsigned n = r.ReadAt(pos, buf, kChunk);
        if (n == 0)
            break;
        for (unsigned i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                end = pos + i + 1;
                return line;
            }
            line += buf[i];
        }
        pos += n;
    }
    end = size;
    return line;
}

bool Lookup(Reader &r, const std::string &reading, std::vector<std::string> &out) {
    out.clear();
    unsigned size = r.Size();
    unsigned lo = 0, hi = size;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        unsigned start = LineStart(r, mid, size);
        if (start >= hi) {
            hi = mid;
            continue;
        }
        unsigned end = 0;
        std::string line = ReadLine(r, start, size, end);
        size_t tab = line.find('\t');
        std::string key = line.substr(0, tab);
        int cmp = std::strcmp(key.c_str(), reading.c_str()); // UTF-8 のバイト順
        if (cmp == 0) {
            while (tab != std::string::npos) {
                size_t next = line.find('\t', tab + 1);
                std::string cand = line.substr(tab + 1, next == std::string::npos ? std::string::npos : next - tab - 1);
                if (!cand.empty())
                    out.push_back(cand);
                tab = next;
            }
            return !out.empty();
        }
        if (cmp < 0)
            lo = end;
        else
            hi = start;
    }
    return false;
}

static void AddUnique(std::vector<U32> &v, const U32 &s) {
    if (!s.empty() && std::find(v.begin(), v.end(), s) == v.end())
        v.push_back(s);
}

std::vector<U32> Candidates(Reader *r, const U32 &text) {
    std::vector<U32> out;
    U32 hira = ToHira(text);
    // カタカナで打った語はカタカナを先頭にする
    bool allKata = !text.empty() && std::all_of(text.begin(), text.end(), [](char32_t c) { return IsKatakana(c) || c == 0x30FC; });
    if (allKata)
        AddUnique(out, text);
    if (r != nullptr && !hira.empty()) {
        std::vector<std::string> found;
        bool exact = Lookup(*r, Encode(hira), found);
        for (const std::string &c : found)
            AddUnique(out, Decode(c));
        // 載っていない、または候補が少ないときは、前から一番長く辞書にある部分（2〜8文字）だけ変換し、
        // 残りはそのままにした候補も足す（例: かいた → 書い + た）
        if (!exact || found.size() < 4) {
            size_t maxLen = std::min<size_t>(hira.size() - 1, 8);
            for (size_t len = maxLen; len >= 2; len--) {
                if (Lookup(*r, Encode(hira.substr(0, len)), found)) {
                    U32 rest = text.substr(len);
                    for (const std::string &c : found) {
                        U32 w = Decode(c);
                        if (w.size() >= 2) // 単漢字は混ぜない（会た、階た…を避ける）
                            AddUnique(out, w + rest);
                    }
                    break;
                }
            }
        }
    }
    AddUnique(out, hira);
    AddUnique(out, ToKata(text));
    return out;
}
} // namespace JpIme
