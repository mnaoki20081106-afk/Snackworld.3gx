// C++ / FashionEditor.hpp / CTRPF 3gx / Snack World — 防具（ファッション）の編集画面
#pragma once

#include "SwHook.hpp"
#include <string>

namespace sw {

bool OpenFashionEditorAt(const CursorTarget &ct);   // カーソルの防具を開く。防具でなければ false
void OpenFashionEditorFromList();                   // 所持一覧から選んで開く
void BulkFashionLevel();                            // 所持している防具全部のレベルを変える
int AskFashionLevel(const std::string &title);      // 1〜5 を選ぶ。閉じたら 0
// 指定服入手用: 一覧から 1 つ選ぶ
bool PickFashionForGet(u32 current, u32 &out, std::string &name);

} // namespace sw
