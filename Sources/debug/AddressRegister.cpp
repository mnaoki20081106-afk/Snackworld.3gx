// C++20 / AddressRegister.cpp / CTRPF 3gx / Snack World — 検索の結果 / Hex Editor の「WP/BP/Monitor」
//
// 選んだアドレスを ブレークポイント / ウォッチポイント / アドレス監視 のどれかに登録する。
// Hex Editor のカーソルはバイト単位なので、アドレスの扱いを登録先ごとに決める:
//  ・ブレークポイント: 命令は 4 バイトなので 4 の倍数に切り下げる（切り下げたら結果に両方出す）
//  ・ウォッチポイント: カーソルのバイトそのまま。大きさは 4 バイト境界をまたがないものだけ選べる
//  ・アドレス監視: 4 バイトの値を出すので 4 の倍数に切り下げる（切り下げたら結果に両方出す）
#include "DebugTools.hpp"
#include <string>

namespace dbg {
using namespace CTRPluginFramework;

namespace {

const Color kGood(120, 177, 89);
const Color kBad(221, 46, 68);

void Result(bool ok, const std::string &text) {
    MessageBox((ok ? kGood : kBad) << (ok ? "OK" : "エラー") << Color::White << "\n\n" + text)();
}

// 切り下げたときの説明
std::string AlignNote(u32 address, u32 used) {
    if (address == used) return "";
    return Utils::Format("\n\n選んだ 0x%08X は 4 の倍数ではないので\n0x%08X にしました。", address, used);
}

} // namespace

void RegisterAddress(u32 address, u32 size, bool isFloat) {
    Keyboard kb(Utils::Format("WP/BP/Monitor\n\nアドレス: 0x%08X", address),
                {"ブレークポイントに追加", "ウォッチポイントに追加", "アドレス監視に追加"});
    const int r = kb.Open();
    if (r < 0) return;

    if (r == 0) {
        const u32 a = address & ~3u;
        const std::string err = AddBreakpoint(a);
        if (err.empty())
            Result(true, Utils::Format("ブレークポイント 0x%08X を追加しました。", a) + AlignNote(address, a));
        else
            Result(false, err);
    } else if (r == 1) {
        AddWatchpointAt(address, size, isFloat);
    } else {
        const u32 a = address & ~3u;
        const std::string err = AddMonitorAddress(a);
        if (err.empty())
            Result(true, Utils::Format("0x%08X を監視に追加しました。", a) + AlignNote(address, a));
        else
            Result(false, err);
    }
}

} // namespace dbg
