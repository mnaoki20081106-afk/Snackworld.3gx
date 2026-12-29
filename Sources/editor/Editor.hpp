// C++ / Editor.hpp / CTRPF 3gx / Snack World Update build — エディターの項目
#pragma once

#include <CTRPluginFramework.hpp>

namespace sw {

// 「エディター」: ホットキー（既定 ZR + ZL）で、カーソルの物をジャラ / スナック / ファッションのエディターで開く。
// 分からない時は、どの所持一覧から選ぶかを聞く
CTRPluginFramework::MenuEntry *CreateEditorEntry();

// 一括変更（⚙️ = メニュー関数。A でその場で実行）
// field: 0 ジャラ 1 レベル 2 ワザ 3 ブレイク 4 おまけ1 5 おまけ2
// エディターの全面画面を閉じた後、CTRPF のメニューの画面を取り直す
void RestoreEditorMenuScreens();
CTRPluginFramework::MenuEntry *CreateBulkFashionLevelEntry();   // 全ぼうぐレベル変更（⚙️）
CTRPluginFramework::MenuEntry *CreateBulkJaraEntry(const std::string &name, int field);
// field: 0 スナック 1 きずな
CTRPluginFramework::MenuEntry *CreateBulkSnackEntry(const std::string &name, int field);

} // namespace sw
