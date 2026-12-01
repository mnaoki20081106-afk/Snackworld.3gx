// C++20 / MenuStyle.hpp / CTRPF 3gx / Snack World — 一覧での描き方の印
#pragma once
#include <CTRPluginFramework.hpp>

namespace CTRPluginFramework {
// 歯車アイコン → チェックボックスの順で描く（GameFunc と MenuFunc の両方があるエントリだけ）。
// 描画は ctrpf/source/PluginMenuHome.cpp（CTRPF 0.7.4 の差し替え）
MenuEntry *AsGearCheck(MenuEntry *entry);
bool IsGearCheckEntry(const MenuEntry *entry);
}
