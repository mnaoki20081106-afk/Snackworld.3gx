// C++20 / AddressMonitor.cpp / CTRPF 3gx / Snack World — アドレス監視
//
// 配布されていたツール（写真 2026-12-02）に寄せる:
//  歯車 → 「アドレスの監視: / 追加されたアドレスの数: N」と [アドレスを追加] [0x…(緑)] の一覧
//  アドレスを選ぶ → [アドレスの変更] [アドレスを削除]
//  上画面の左下に「AAAAAAAA VVVVVVVV」（アドレスと 4 バイトの値、16 進）を出し続ける
// 登録は電源を切るまで（ファイルには保存しない）
#include "DebugTools.hpp"
#include <string>
#include <vector>

namespace dbg {
using namespace CTRPluginFramework;

namespace {

std::vector<u32> sAddrs;
constexpr size_t kMax = 16;   // 上画面の左下に縦に並べられる数

bool AskAddress(const std::string &msg, u32 start, u32 &out) {
    for (;;) {
        Keyboard kb(msg);
        kb.IsHexadecimal(true);
        u32 v = start;
        if (kb.Open(v, start) < 0) return false;
        if (Process::CheckAddress(v, MEMPERM_READ)) { out = v; return true; }
        MessageBox(Color(221, 46, 68) << "エラー" << Color::White << "\n\n有効なアドレスではありません。")();
        start = v;
    }
}

bool DrawMonitor(const Screen &scr) {
    if (!scr.IsTop || sAddrs.empty()) return false;
    int y = 240 - 10 * (int)sAddrs.size();
    for (u32 a : sAddrs) {
        u32 v = 0;
        const bool ok = Process::CheckAddress(a, MEMPERM_READ) && Process::Read32(a, v);
        scr.Draw(ok ? Utils::Format("%08X %08X", a, v) : Utils::Format("%08X --------", a), 0, y, Color::White, Color::Black);
        y += 10;
    }
    return true;
}

} // namespace

void AddressMonitorInit() { OSD::Run(DrawMonitor); }

void AddressMonitorMenu(MenuEntry *) {
    for (;;) {
        std::vector<std::string> opts{"アドレスを追加"};
        for (u32 a : sAddrs) opts.push_back(Color(120, 177, 89) << Utils::Format("0x%08X", a));
        Keyboard kb(Utils::Format("アドレスの監視:\n\n追加されたアドレスの数: %d", (int)sAddrs.size()), opts);
        const int r = kb.Open();
        if (r < 0) return;
        if (r == 0) {
            if (sAddrs.size() >= kMax) {
                MessageBox(Color(221, 46, 68) << "エラー" << Color::White << Utils::Format("\n\nこれ以上追加できません（最大 %d）。", (int)kMax))();
                continue;
            }
            u32 a;
            if (AskAddress("監視したいアドレス", sAddrs.empty() ? 0 : sAddrs.back(), a)) sAddrs.push_back(a);
            continue;
        }
        const size_t i = r - 1;
        Keyboard sub(Utils::Format("アドレスの設定:\n\nアドレス: 0x%08X", sAddrs[i]), {"アドレスの変更", "アドレスを削除"});
        const int s = sub.Open();
        if (s == 0) {
            u32 a;
            if (AskAddress("監視したいアドレス", sAddrs[i], a)) sAddrs[i] = a;
        } else if (s == 1) {
            sAddrs.erase(sAddrs.begin() + i);
        }
    }
}

// 検索 / Hex Editor から: 監視に足す。エラーなら文、足せたら空
std::string AddMonitorAddress(u32 address) {
    for (u32 a : sAddrs)
        if (a == address) return "このアドレスはもう監視しています。";
    if (sAddrs.size() >= kMax) return Utils::Format("これ以上追加できません（最大 %d）。", (int)kMax);
    sAddrs.push_back(address);
    return "";
}

} // namespace dbg
