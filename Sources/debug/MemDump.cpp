// C++20 / MemDump.cpp / CTRPF 3gx / Snack World — 戦闘中のメモリを SD に保存（解析用）
//
// 戦闘の管理 = [[0x804CA8]]（実機の BP で r0 / r7 = 0x0C16CF38 だったもの）。その先頭から 0xA0000 バイトを保存する。
// この範囲に入っているもの（実機の値から）:
//   +0x18160 + 番号*0xA70  キャラの記録（42 件）
//   +0xB6D8 〜             行動パケットのキュー（0x4C ずつ）
//   +0x8F018 / +0x8F230    AI の作業領域（キャラ 1 / キャラ 2、0x218 ずつ）
// 読めないページは 0 で埋める。ファイルの先頭 16 バイトは見出し（"SWBD", 管理のアドレス, 大きさ, 版）。
// 保存先: /luma/plugins/00040000001C1800/dump/battle_NN.bin（空いている番号）
#include "DebugTools.hpp"
#include <cstring>
#include <vector>

namespace dbg {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kBattleRoot = 0x00804CA8;
constexpr u32 kDumpSize   = 0xA0000;
const char *const kDumpDir = "/luma/plugins/00040000001C1800/dump";
}

void BattleDumpMenu(MenuEntry *) {
    u32 p = 0, battle = 0;
    if (!Process::Read32(kBattleRoot, p) || p == 0 || !Process::Read32(p, battle) || battle == 0) {
        MessageBox("戦闘中ではありません（[[0x804CA8]] が 0）")();
        return;
    }
    Directory::Create(kDumpDir);
    std::string path;
    for (int i = 0; i < 100; ++i) {
        path = Utils::Format("%s/battle_%02d.bin", kDumpDir, i);
        if (!File::Exists(path)) break;
    }
    File f;
    if (File::Open(f, path, File::RWC | File::TRUNCATE) != 0) {
        MessageBox("ファイルを作れません:\n" + path)();
        return;
    }
    const u32 head[4] = {0x44425753 /* "SWBD" */, battle, kDumpSize, 1};
    f.Write(head, sizeof(head));
    std::vector<u8> page(0x1000);
    u32 unreadable = 0;
    for (u32 off = 0; off < kDumpSize; off += 0x1000) {
        const u32 a = battle + off;
        // 管理は 0x1000 境界とは限らないので、ページの頭と終わりの両方を確かめる
        if (Process::CheckAddress(a, MEMPERM_READ) && Process::CheckAddress(a + 0xFFF, MEMPERM_READ))
            std::memcpy(page.data(), reinterpret_cast<const void *>(a), 0x1000);
        else {
            std::memset(page.data(), 0, 0x1000);
            ++unreadable;
        }
        f.Write(page.data(), 0x1000);
    }
    f.Flush();
    f.Close();
    MessageBox(Utils::Format("保存しました\n%s\n戦闘の管理 %08lX / 0x%lX バイト（読めないページ %lu）",
                             path.c_str(), (unsigned long)battle, (unsigned long)kDumpSize, (unsigned long)unreadable))();
}

} // namespace dbg
