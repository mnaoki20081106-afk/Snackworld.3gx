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
static const unsigned kBlock = 8192;

// i 番目の見出し。まだなら読む
const Dict::Mark &Dict::_Mark(size_t i) {
    Mark &m = _index[i];
    if (m.read)
        return m;
    // 区切りの頭から後の、最初の行頭と、その行のよみ（1 行は 512 バイトより短い）
    char buf[512];
    const unsigned at = static_cast<unsigned>(i) * kBlock, pos = at == 0 ? 0 : at - 1;
    const unsigned n = _r->ReadAt(pos, buf, sizeof(buf));
    unsigned k = 0;
    if (at != 0) {
        while (k < n && buf[k] != '\n')
            k++;
        k++;
    }
    m.read = true;
    m.off = _size;
    std::memset(m.key, 0, sizeof(m.key));
    if (k >= n) {
        std::memset(m.key, 0xFF, sizeof(m.key) - 1);   // 行が始まらない区切りは、一番後ろに並ぶ物として扱う
        return m;
    }
    m.off = pos + k;
    if (n - k < sizeof(m.key) && pos + n < _size)
        _r->ReadAt(m.off, m.key, sizeof(m.key) - 1);
    else
        std::memcpy(m.key, buf + k, std::min<unsigned>(n - k, sizeof(m.key) - 1));
    for (k = 0; k < sizeof(m.key); k++)
        if (m.key[k] == '\t' || m.key[k] == '\n') {
            std::memset(m.key + k, 0, sizeof(m.key) - k);
            break;
        }
    return m;
}

// i 番目の区切り（見出しの行頭から、次の見出しの行頭まで）
const std::string &Dict::_Block(size_t i) {
    int k = 0;
    for (int j = 0; j < kKeep; j++) {
        if (_have[j] == i + 1) {
            _used[j] = ++_clock;
            return _data[j];
        }
        if (_used[j] < _used[k])
            k = j;
    }
    const unsigned from = _Mark(i).off, to = i + 1 < _index.size() ? _Mark(i + 1).off : _size;
    _data[k].resize(to - from);
    unsigned done = 0;
    while (done < to - from) {
        const unsigned n = _r->ReadAt(from + done, &_data[k][done], to - from - done);
        if (n == 0)
            break;
        done += n;
    }
    _data[k].resize(done);
    _have[k] = done == to - from ? i + 1 : 0;
    _used[k] = ++_clock;
    return _data[k];
}

bool Dict::Lookup(const U32 &reading, std::vector<std::string> &out, bool *more) {
    out.clear();
    if (more != nullptr)
        *more = false;
    if (_r == nullptr || reading.empty())
        return false;
    if (_index.empty()) {
        _size = _r->Size();
        _index.assign((_size + kBlock - 1) / kBlock, Mark{false, 0, {}});
    }
    if (_index.empty())
        return false;
    const std::string key = Encode(reading);   // UTF-8 のバイト順
    const auto cmp = [&](size_t i) { return std::strncmp(_Mark(i).key, key.c_str(), sizeof(Mark::key) - 1); };
    size_t lo = 0, hi = _index.size();   // 見出しがよみより小さい最後の区切りから
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (cmp(mid) < 0) lo = mid + 1;
        else hi = mid;
    }
    const std::string head = key + '\t';
    const size_t first = lo ? lo - 1 : 0;
    if (more != nullptr) {
        // このよみで始まる行は、あるなら必ず first の中か、その次の区切りの頭にある
        const std::string &d = _Block(first);
        *more = d.compare(0, key.size(), key) == 0 || d.find('\n' + key) != std::string::npos ||
                (first + 1 < _index.size() && std::strncmp(_Mark(first + 1).key, key.c_str(), std::min(key.size(), sizeof(Mark::key) - 1)) == 0);
    }
    for (size_t b = first; b < _index.size() && (b < lo || cmp(b) == 0); b++) {
        const std::string &d = _Block(b);
        size_t at = 0;
        if (d.compare(0, head.size(), head) != 0) {
            at = d.find('\n' + head);
            if (at == std::string::npos)
                continue;
            at++;
        }
        const size_t end = std::min(d.find('\n', at), d.size());
        size_t tab = at + key.size();
        while (tab < end) {
            const size_t next = std::min(d.find('\t', tab + 1), end);
            if (next > tab + 1)
                out.push_back(d.substr(tab + 1, next - tab - 1));
            tab = next;
        }
        return !out.empty();
    }
    return false;
}

// ---------------------------------------------------------------------------
// 文節
// ---------------------------------------------------------------------------
// かなのままにする語（助詞・助動詞・よく使うかなの語）
static const char32_t *const kKanaWords[] = {
    U"は", U"が", U"を", U"に", U"で", U"と", U"も", U"の", U"へ", U"や", U"か", U"な", U"ね", U"よ", U"ぞ", U"ぜ", U"わ", U"さ",
    U"だ", U"た", U"て", U"ば", U"う", U"ん", U"から", U"まで", U"より", U"だけ", U"など", U"って", U"です", U"ます", U"でした",
    U"ました", U"ません", U"ましょう", U"まして", U"だった", U"ない", U"なかった", U"なく", U"たい", U"たく", U"する", U"した", U"して",
    U"しない", U"します", U"しました", U"しよう", U"しか", U"れる", U"られる", U"せる", U"ください", U"くん", U"ちゃん", U"さん", U"さま",
    U"ている", U"てる", U"てた", U"ていた", U"いる", U"いた", U"ある", U"あった", U"なる", U"なった", U"なら", U"こと", U"もの", U"とき",
    U"これ", U"それ", U"あれ", U"どれ", U"この", U"その", U"あの", U"どの", U"ここ", U"そこ", U"どこ", U"いい", U"よう", U"ように",
    U"ありがとう", U"おはよう", U"ございます", U"こんにちは", U"こんばんは", U"よろしく", U"おねがいします", U"けど", U"ので", U"のに", U"でも", U"とても", U"もう", U"また", U"のは", U"には", U"では", U"とは", U"かも",
};
static const size_t kMaxWord = 10;   // 辞書を引く長さ

static bool IsKanaWord(const U32 &s) {
    for (const char32_t *w : kKanaWords)
        if (s == w)
            return true;
    return false;
}

// 一番短い（語の数が少なく、分からないかなが少ない）分け方を選ぶ。語 = 1、かなの語 = 2、分からないかな = 3
// 前の字とくっついていて、そこで切れない字
static bool NoHead(char32_t c) {
    return c == 0x30FC || c == U'ん' || c == U'っ' || c == U'ゃ' || c == U'ゅ' || c == U'ょ' || c == U'ゎ' ||
           c == U'ぁ' || c == U'ぃ' || c == U'ぅ' || c == U'ぇ' || c == U'ぉ';
}

struct Piece { size_t from, len; int kind; };
static std::vector<Piece> Pieces(Dict &d, const U32 &text) {
    const U32 h = ToHira(text);
    const size_t n = h.size();
    const int kInf = 1 << 29;
    struct Node { int cost; size_t from; int kind; };
    std::vector<Node> best(n + 1, Node{kInf, 0, 0});
    best[0] = {0, 0, 0};
    std::vector<std::string> found;
    for (size_t i = 0; i < n; i++) {
        const auto put = [&](size_t len, int kind, int cost) {
            Node &t = best[i + len];
            if (best[i].cost + cost < t.cost)
                t = {best[i].cost + cost, i, kind};
        };
        put(1, 3, 130);
        if (NoHead(h[i]))
            continue;
        if (IsKatakana(text[i])) {   // カタカナで打った所は 1 つの語
            if (i == 0 || !IsKatakana(text[i - 1])) {
                size_t len = 1;
                while (i + len < n && (IsKatakana(text[i + len]) || text[i + len] == 0x30FC)) len++;
                put(len, 1, 50);
            }
            continue;
        }
        bool more = true;                // 今のよみで始まる語がまだ辞書にあるか。無ければ、もっと長い物は引かない
        for (size_t len = 1; len <= std::min(kMaxWord, n - i) && !IsKatakana(text[i + len - 1]); len++) {
            if (i + len < n && NoHead(h[i + len]))
                continue;
            const U32 w = h.substr(i, len);
            if (IsKanaWord(w))
                put(len, 2, len >= 2 ? 60 : best[i].kind == 1 ? 50 : best[i].kind == 2 ? 70 : 90);
            if (len >= 2 && more && d.Lookup(w, found, &more))
                put(len, 1, 100 - 5 * static_cast<int>(len));
        }
    }
    std::vector<Piece> out;
    for (size_t at = n; at > 0; at = best[at].from)
        out.push_back({best[at].from, at - best[at].from, best[at].kind});
    std::reverse(out.begin(), out.end());
    return out;
}

static bool AllKata(const U32 &s) {
    return std::all_of(s.begin(), s.end(), [](char32_t c) { return IsKatakana(c) || c == 0x30FC; });
}

std::vector<Segment> Split(Dict &d, const U32 &text) {
    std::vector<Segment> out;
    std::vector<std::string> found;
    const U32 h = ToHira(text);
    if (text.empty())
        return out;
    Segment s;
    if (AllKata(text) || d.Lookup(h, found)) {
        s.reading = text;
        s.word = text.size();
        out.push_back(s);
        return out;
    }
    for (const Piece &p : Pieces(d, text)) {
        if (out.empty() || p.kind == 1) {
            s.reading.clear();
            s.word = p.kind == 1 ? p.len : 0;
            out.push_back(s);
        }
        out.back().reading += text.substr(p.from, p.len);
    }
    return out;
}

Segment One(Dict &d, const U32 &text) {
    Segment s;
    s.reading = text;
    const std::vector<Segment> v = Split(d, text);
    s.word = v.empty() ? 0 : v[0].word;
    return s;
}

static void AddUnique(std::vector<U32> &v, const U32 &s) {
    if (!s.empty() && std::find(v.begin(), v.end(), s) == v.end())
        v.push_back(s);
}

void Fill(Dict &d, Segment &s, bool (*usable)(const U32 &)) {
    const U32 h = ToHira(s.reading);
    std::vector<std::string> found;
    std::vector<U32> &out = s.cands;
    out.clear();
    s.index = 0;
    const auto add = [&](size_t len, size_t least = 1) {
        if (len == 0 || len > h.size() || (len < h.size() && NoHead(h[len]) && len != s.word) || !d.Lookup(h.substr(0, len), found))
            return false;
        for (const std::string &c : found) {
            const U32 k = Decode(c);
            if (k.size() < least)
                continue;
            const U32 w = k + s.reading.substr(len);
            if (usable == nullptr || usable(w))
                AddUnique(out, w);
        }
        return true;
    };
    // カタカナで打った語と、普段かなで書く所は、そのままを先頭にする
    if (s.word == 0 || AllKata(s.reading.substr(0, s.word)) || (h.size() >= 2 && IsKanaWord(h)))
        AddUnique(out, s.reading);
    add(s.word);
    const bool exact = s.word == h.size() ? !found.empty() : add(h.size());
    if (!exact || out.size() < 4)            // 少なければ、もっと短い語 + 残りのかな も足す（例: かいた → 書い + た）
        for (size_t len = std::min(h.size(), kMaxWord); len-- > 2;)
            if (len != s.word && add(len, 2))   // 漢字 1 文字は混ぜない（会た、階た…を避ける）
                break;
    AddUnique(out, h);
    AddUnique(out, ToKata(s.reading));
}
} // namespace JpIme
