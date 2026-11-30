// C++ / Includes/CtrpfData.hpp / CTRPF 3gx (libctrpf 0.7.4) / Snack World
#pragma once

namespace SW {
namespace CtrpfData {

// System::OnAbort を設定する。プラグインが abort（赤画面）したとき:
//  - CTRPFData.bin の「前回 ON のエントリ」の件数を 0 にする（次の起動で同じエントリが自動で ON になって
//    また落ちる、を繰り返さない。メニューのホットキー・設定・お気に入り・エントリのホットキーは残す）
//  - abort_log.txt にスタック上のプラグインのコードアドレスを書く（Snackworld.elf で addr2line して場所を引く）
// main() の最初で 1 回呼ぶ。
void InstallAbortGuard();

} // namespace CtrpfData
} // namespace SW
