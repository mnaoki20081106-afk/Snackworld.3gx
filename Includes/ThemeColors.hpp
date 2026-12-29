// C++ / Includes/ThemeColors.hpp / CTRPF 3gx / Snack World — 設定 → CTRPFの色変更（Mana.3gx と同じ構成）
#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
constexpr const char *kThemeFolder = "CTRPFの色変更";
// 保存した色を読む。メニューを作る前に 1 回呼ぶ
void LoadThemeColors();
// メニューの毎フレーム（ゲーミング）
void ThemeTick();
// 色選択の画面を開く。決めたら true（color が変わる）
bool PickColor(CTRPluginFramework::Color &color);
// 4 秒で 1 周する虹色（bright = 明るさ 0〜255）
CTRPluginFramework::Color Rainbow(int bright);
// フォルダを作る。エントリの番号（Uid）を動かさないように、ほかの項目を全部作った後に呼ぶ
CTRPluginFramework::MenuFolder *MakeThemeFolder();
} // namespace SW
