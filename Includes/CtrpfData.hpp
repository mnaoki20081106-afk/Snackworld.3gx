// C++ / Includes/CtrpfData.hpp / CTRPF 3gx (libctrpf 0.7.4) / Snack World
#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
namespace CtrpfData {

// System::OnAbort を設定する。プラグインが abort（赤画面）したとき:
//  - CTRPFData.bin の「前回 ON のエントリ」の件数を 0 にする（次の起動で同じエントリが自動で ON になって
//    また落ちる、を繰り返さない。メニューのホットキー・設定・お気に入り・エントリのホットキーは残す）
//  - abort_log.txt にスタック上のプラグインのコードアドレスを書く（Snackworld.elf で addr2line して場所を引く）
// main() の最初で 1 回呼ぶ。
void InstallAbortGuard();

// CTRPF は「前回 ON」「お気に入り」「エントリのホットキー」をエントリの作成順の番号（Uid）で保存するので、
// メニューの並びが変わると別のエントリに付いてしまう（「一度だけ実行」系が勝手に ON になる等）。
// InitMenu の後・Run の前に呼ぶ: メニューの並び（名前の一覧）が前回と違えば、その 3 つを消す。
// 並びの指紋は menu_layout.bin に保存する
void ForgetIfMenuChanged(const CTRPluginFramework::PluginMenu &menu);

} // namespace CtrpfData
} // namespace SW
