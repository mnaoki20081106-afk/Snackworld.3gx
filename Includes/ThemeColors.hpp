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
// 変わり続ける虹色。色の並びと速さは使う所ごとに別で、速さは保存される
enum class GamingUse { Menu, Entity, Terrain };
CTRPluginFramework::Color Rainbow(GamingUse use);
void GamingSpeedMenu(GamingUse use);    // 速さを入れる画面
// フォルダを作る。エントリの番号（Uid）を動かさないように、ほかの項目を全部作った後に呼ぶ
CTRPluginFramework::MenuFolder *MakeThemeFolder();
} // namespace SW
