// C++20 / MenuStyle.hpp / CTRPF 3gx / Snack World — 一覧での描き方の印
#pragma once
#include <CTRPluginFramework.hpp>

namespace CTRPluginFramework {
// ⚙️▶︎チェック: 未設定の間は ⚙️（A で歯車＝MenuFunc を開く）、設定済みになるとチェックボックス（A で ON/OFF）。
// GameFunc と MenuFunc の両方があるエントリだけ。設定済みにするのは MenuFunc 側で SetGearConfigured を呼ぶ。
// ON のエントリ（前回 ON の読み込みを含む）は設定済み扱い。
// 描画と A の処理は ctrpf/source/PluginMenuHome.cpp（CTRPF 0.7.4 の差し替え）。設定済みかどうかは保存しない
MenuEntry *AsGearCheck(MenuEntry *entry);
void SetGearConfigured(MenuEntry *entry);
bool IsGearCheckUnset(const MenuEntry *entry);

// メニューの中の入力欄。A で、名前からチートを探す画面を開く。1 つだけ
MenuEntry *CreateSearchField(const std::string &name, const std::string &note);
bool IsSearchField(const MenuEntry *entry);
}
