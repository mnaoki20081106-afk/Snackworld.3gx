// C++ / Editor.hpp / CTRPF 3gx / Snack World Update build — one menu entry, one hotkey for both editors
#pragma once

#include <CTRPluginFramework.hpp>

namespace sw {

// Hotkey (L + Y): jara under the cursor (item list jara tab / jara holder) -> jara editor,
// snack under the cursor (snack list) -> snack editor, anything else -> notification only.
void EditorEntry(CTRPluginFramework::MenuEntry *entry);
CTRPluginFramework::MenuEntry *CreateEditorEntry();

// Snackworld.3gx: ジャラ / スナックを別々のエントリにしたもの（同じホットキー L + Y）
CTRPluginFramework::MenuEntry *CreateJaraEditorEntry();
CTRPluginFramework::MenuEntry *CreateSnackEditorEntry();
// ジャラ / スナックエディターのホットキーを同じにする（片方を変えたらもう片方も）。メニューの毎フレームとエントリから呼ぶ
void SyncEditorHotkeys();

// 一括変更（⚙️ = メニュー関数。A でその場で実行）
// field: 0 ジャラ 1 レベル 2 ワザ 3 ブレイク 4 おまけ1 5 おまけ2
// エディターの全面画面を閉じた後、CTRPF のメニューの画面を取り直す
void RestoreEditorMenuScreens();
CTRPluginFramework::MenuEntry *CreateFashionEditorEntry();      // Fashion Editor（ホットキーは上の 2 つと共通）
CTRPluginFramework::MenuEntry *CreateBulkFashionLevelEntry();   // 全ぼうぐレベル変更（⚙️）
CTRPluginFramework::MenuEntry *CreateBulkJaraEntry(const std::string &name, int field);
// field: 0 スナック 1 きずな
CTRPluginFramework::MenuEntry *CreateBulkSnackEntry(const std::string &name, int field);

} // namespace sw
