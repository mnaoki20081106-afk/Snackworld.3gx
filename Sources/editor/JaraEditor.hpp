// C++ / JaraEditor.hpp / CTRPF 3gx / Snack World — jara edit screen
#pragma once

#include "SwHook.hpp"
#include <string>

namespace sw {

// Opens the edit screen for the jara the target points at. False (nothing shown) when the target is not a
// jara or its handle does not match the jara in that slot.
bool OpenJaraEditorAt(const CursorTarget &ct);
// The cursor could not be identified: pick from all owned jara (grid), edit, back to the grid until B.
void OpenJaraEditorFromList();

// 全ジャラ一括: 値を 1 回選んで、所持しているジャラ（武器だけ。ドリンク・コロンは除く）全部に同じ値を書く
enum class JaraBulk { Kind, Level, Waza, Break, Omake1, Omake2 };
void BulkJara(JaraBulk what);

// お宝ハック / ジャラ入手（get = true）用: ジャラ一覧（ジャラ変更と同じ画面）から 1 種類選ぶ / 持ち物一覧でカーソルが合っているジャラ（ドリンク・コロン含む）の ID。
// name = 表示名（表に無ければ ID）
bool PickJaraForReward(u32 current, u32 &out, std::string &name, bool get = false);
// type = マスター +0xC の種類（0x0A ジャラ, 0x32 ドリンク/コロン, 0x14 ヘルメット, 0x1E アーマー, 0x28 アクセ, 0x3C 消費, 0x46 素材。分からなければ 0）
bool CursorJaraId(u32 &out, std::string &name, u8 *type = nullptr);

} // namespace sw
