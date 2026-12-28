// C++ / Includes/ThemeColors.hpp / CTRPF 3gx / Snack World — 設定 → CTRPFの色変更（Mana.3gx と同じ構成）
#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
constexpr const char *kThemeFolder = "CTRPFの色変更";
// 保存した色を読む。メニューを作る前に 1 回呼ぶ
void LoadThemeColors();
// メニューの毎フレーム（ゲーミング）
void ThemeTick();
// フォルダを作る。エントリの番号（Uid）を動かさないように、ほかの項目を全部作った後に呼ぶ
CTRPluginFramework::MenuFolder *MakeThemeFolder();
} // namespace SW
