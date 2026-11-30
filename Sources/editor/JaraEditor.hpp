// C++ / JaraEditor.hpp / CTRPF 3gx / Snack World — jara edit screen
#pragma once

#include "SwHook.hpp"

namespace sw {

// Opens the edit screen for the jara the target points at. False (nothing shown) when the target is not a
// jara or its handle does not match the jara in that slot.
bool OpenJaraEditorAt(const CursorTarget &ct);
// The cursor could not be identified: pick from all owned jara (grid), edit, back to the grid until B.
void OpenJaraEditorFromList();

} // namespace sw
