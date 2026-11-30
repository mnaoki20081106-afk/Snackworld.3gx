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

} // namespace sw
