// 日本語キーボードで打ちながら、上画面のメニューを絞り込む（メニューの「チートを検索」）
#pragma once
#include "JpIme.hpp"

namespace CTRPluginFramework
{
    class JpSearch
    {
    public:
        virtual ~JpSearch() {}
        // words[0] = 打った文字、残り = その変換の候補。waiting = 変換の候補がまだ（0 件なら前の一覧のままにする）
        virtual void Filter(const std::vector<JpIme::U32> &words, bool waiting) = 0;
        virtual void Move(int delta) = 0;       // 十字キーの上下
        virtual bool CanUse(void) = 0;          // A で使える物があるか
        virtual void RenderTop(void) = 0;
        virtual const char *Hint(void) { return "チートを検索"; }   // 何も打っていない時に、入力欄に出す字
    };

    enum class SearchEnd { Cancel, Show, Use };     // B / 決定・START / A
    SearchEnd RunJpSearch(JpSearch &search, const std::string &text);    // text = 最初から入れておく文字
}
