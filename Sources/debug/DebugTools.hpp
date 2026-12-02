// C++20 / DebugTools.hpp / CTRPF 3gx / Snack World — デバッグツール（電卓・アドレス監視）
#pragma once
#include <CTRPluginFramework.hpp>

namespace dbg {

// 電卓（プログラマー電卓）。歯車エントリの MenuFunc
void CalculatorMenu(CTRPluginFramework::MenuEntry *entry);

// アドレス監視: 歯車で監視するアドレスを足す / 変える / 消す。
// 登録があれば上画面の左下に「アドレス 値」を出し続ける（メニューを開いている間も）
void AddressMonitorMenu(CTRPluginFramework::MenuEntry *entry);
void AddressMonitorInit();

// ブレークポイント管理: 歯車で追加 / 有効・無効 / 削除。当たるとゲームを止めてレジスタ画面を出す
void BreakpointMenu(CTRPluginFramework::MenuEntry *entry);   // OSD コールバックを登録（main で 1 回）

} // namespace dbg
