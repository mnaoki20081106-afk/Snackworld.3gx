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

// よみがちょうど一致する行の候補を返す（二分探索）
bool Lookup(Reader &r, const std::string &reading, std::vector<std::string> &out);

// 変換候補の一覧を作る。
// 1. 辞書にそのまま載っている候補
// 2. 無いか少なければ、前から一番長く載っている部分を変換し、残りはかなのまま（例: かいた → 書い + た）
// 3. ひらがな、カタカナ（重複は除く）
std::vector<U32> Candidates(Reader *r, const U32 &text);
} // namespace JpIme
