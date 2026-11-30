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

// 一括変更（ON にしてメニューを閉じると 1 回実行し、自動で OFF に戻る）
// field: 0 ジャラ 1 レベル 2 ワザ 3 ブレイク 4 おまけ1 5 おまけ2
CTRPluginFramework::MenuEntry *CreateBulkJaraEntry(const std::string &name, int field);
// field: 0 スナック 1 きずな
CTRPluginFramework::MenuEntry *CreateBulkSnackEntry(const std::string &name, int field);

} // namespace sw
