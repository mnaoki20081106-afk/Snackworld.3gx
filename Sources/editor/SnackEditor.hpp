// C++ / SnackEditor.hpp / CTRPF 3gx / Snack World — snack edit screen
#pragma once

#include "SwHook.hpp"
#include <string>
#include <vector>

namespace sw {

// Opens the edit screen for the snack the target points at. False when the target is not a snack.
bool OpenSnackEditorAt(const CursorTarget &ct);
// The cursor could not be identified: pick from all owned snacks, edit, back to the list until B.
void OpenSnackEditorFromList();

// スナック変更と同じ顔の一覧（人物 / モンスター / ボス）でキャラを選ぶ。ジャラワザの「キャラから選ぶ」用
bool PickCharaGrid(const std::string &title, u32 &param);

// スナック入手用: スナック変更と同じ一覧から 1 体選ぶ。name = 表示名
bool PickSnackForGet(u32 current, u32 &out, std::string &name, bool model = false);   // model = 主人公モデル変更

// 出現モンスター変更: 下画面 = スナックの一覧（選ぶと追加）、上画面 = 出現リスト（十字キー上で移り、A で消す）
// 開けなければ false
bool EditSpawnList(std::vector<u32> &list, size_t limit);

// 全スナック一括: 種類（param id）/ きずな を所持スナック全部に書く
enum class SnackBulk { Kind, Kizuna };
void BulkSnack(SnackBulk what);

} // namespace sw
