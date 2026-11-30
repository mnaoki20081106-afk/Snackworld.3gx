// C++ / SnackEditor.hpp / CTRPF 3gx / Snack World — snack edit screen
#pragma once

#include "SwHook.hpp"

namespace sw {

// Opens the edit screen for the snack the target points at. False when the target is not a snack.
bool OpenSnackEditorAt(const CursorTarget &ct);

} // namespace sw
