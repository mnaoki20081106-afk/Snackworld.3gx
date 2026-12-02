// C++20 / DebugTools.hpp / CTRPF 3gx / Snack World — デバッグツール（電卓・アドレス監視）
#pragma once
#include <CTRPluginFramework.hpp>
#include <string>

namespace dbg {

// 電卓（プログラマー電卓）。歯車エントリの MenuFunc
void CalculatorMenu(CTRPluginFramework::MenuEntry *entry);

// アドレス監視: 歯車で監視するアドレスを足す / 変える / 消す。
// 登録があれば上画面の左下に「アドレス 値」を出し続ける（メニューを開いている間も）
void AddressMonitorMenu(CTRPluginFramework::MenuEntry *entry);
void AddressMonitorInit();

// ブレークポイント管理: 歯車で追加 / 有効・無効 / 削除。当たるとゲームを止めてレジスタ画面を出す
void BreakpointMenu(CTRPluginFramework::MenuEntry *entry);
void BreakpointInit(CTRPluginFramework::PluginMenu &menu);   // 止まった BP の画面をプラグインスレッドで回すコールバックを登録
std::string AddBreakpoint(u32 address);   // エラーなら文、置けたら空
void HexEditorOpen(u32 address);          // CTRPF の Hex Editor（メニューの中から）
bool RunCtrpfHexEditor(u32 address);      // CtrpfHex.cpp。CTRPF のプラグインスレッドから

// ウォッチポイント管理（CPU のウォッチポイント 2 個）: 当たった命令のアドレスを止めずに記録
void WatchpointMenu(CTRPluginFramework::MenuEntry *entry);
void WatchpointInit();   // 新しく当たった命令を OSD で知らせるコールバックを登録（main で 1 回）   // OSD コールバックを登録（main で 1 回）

// 検索の結果 / Hex Editor の「WP/BP/Monitor」: そのアドレスを BP / WP / アドレス監視のどれに登録するか選んで登録
// （ctrpf/source の PluginMenu_SearchMenu.cpp / HexEditor.cpp から呼ぶ）
void RegisterAddress(u32 address, u32 size, bool isFloat);
void AddWatchpointAt(u32 address, u32 size, bool isFloat);   // Watchpoints.cpp
std::string AddMonitorAddress(u32 address);                   // AddressMonitor.cpp。エラーなら文

// 戦闘メモリ保存: [[0x804CA8]] から 0xA0000 バイトを SD の dump/battle_NN.bin に（MemDump.cpp）
void BattleDumpMenu(CTRPluginFramework::MenuEntry *entry);

} // namespace dbg
