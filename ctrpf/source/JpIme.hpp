// 日本語入力の中身（3DS に依存しない部分）。かな変換と kanji-list.txt の検索
#pragma once

#include <string>
#include <vector>

namespace JpIme {
using U32 = std::u32string;

// UTF-8 <-> コードポイント列
U32         Decode(const std::string &s);
std::string Encode(const U32 &s);
std::string Encode(char32_t c);

bool     IsHiragana(char32_t c);
bool     IsKatakana(char32_t c);
bool     IsKana(char32_t c); // ひらがな・カタカナ・長音
char32_t ToHira(char32_t c);
char32_t ToKata(char32_t c);
U32      ToHira(const U32 &s);
U32      ToKata(const U32 &s);

// 濁点・半濁点・小文字の切り替え。付けられない文字は 0 を返す
char32_t ToggleDakuten(char32_t c);
char32_t ToggleHandakuten(char32_t c);
char32_t ToggleSmall(char32_t c);

// kanji-list.txt（よみ<TAB>候補<TAB>候補...、よみの UTF-8 バイト順）を読む口
class Reader {
public:
    virtual ~Reader() {}
    virtual unsigned Size(void) = 0;
    // off から len バイト読む。読めたバイト数を返す
    virtual unsigned ReadAt(unsigned off, char *buf, unsigned len) = 0;
};

// 辞書。8KB ごとの区切りを二分探索で引く。区切りの見出しは、通った所だけを読んで覚えておく（全体を読む時は無い）
class Dict {
public:
    void SetReader(Reader *r) { _r = r; }
    // よみがちょうど一致する行の候補を返す。more = このよみで始まる、もっと長いよみがあるかもしれない（false なら絶対に無い）
    bool Lookup(const U32 &reading, std::vector<std::string> &out, bool *more = nullptr);

private:
    struct Mark { bool read; unsigned off; char key[16]; };   // key = その区切りの最初のよみ（5 文字まで）。行の始まりが無い区切りは off = 辞書の大きさ
    static const int kKeep = 4;                // 覚えておく区切りの数（8KB × 4）
    const Mark &_Mark(size_t i);
    const std::string &_Block(size_t i);

    Reader            *_r{nullptr};
    std::vector<Mark>  _index;
    unsigned           _size{0};
    size_t             _have[kKeep]{};         // 読んである区切り（番号 + 1）
    unsigned           _used[kKeep]{};         // 最後に使った時（古い物から捨てる）
    std::string        _data[kKeep];
    unsigned           _clock{0};
};

// 文節。よみの前から word 文字が辞書の語、残りは助詞などのかな（word = 0 は全部かな）
struct Segment {
    U32              reading;
    size_t           word{0};
    std::vector<U32> cands;
    int              index{0};
    const U32 &Text(void) const { return cands[index]; }
};

// よみを文節に分ける（例: わたしのなまえは → 私の / 名前は）。辞書にそのまま載っていれば 1 つ
std::vector<Segment> Split(Dict &d, const U32 &text);
// 1 つの文節として扱う（範囲を手で変えた時）
Segment One(Dict &d, const U32 &text);
// 候補を作る。usable が false を返す候補（字の形が無いなど）は除く
void Fill(Dict &d, Segment &s, bool (*usable)(const U32 &));
} // namespace JpIme
