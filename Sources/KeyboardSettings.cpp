// C++20 / KeyboardSettings.cpp / CTRPF 3gx — 「設定 > キーボード設定」（ctrpf/source/JpKeyboard.cpp の動きを変える）
// どちらも歯車だけの項目で、CTRPF の「前回 ON」には保存されないので、KeyboardSettings.bin に自分で保存する
#include "Cheats.hpp"
#include "KeyboardSettings.hpp"

namespace CTRPluginFramework {
extern bool (*JpFlickTapCycle)(void);   // 同じキーを続けてタップすると次の文字にするか
extern int JpFlickDistance;             // 何ドット動かしたらフリックにするか
}

namespace SW {
using namespace CTRPluginFramework;
namespace {

constexpr const char *kFile = "KeyboardSettings.bin";
constexpr u32 kMagic = 0x3142594B;      // "KYB1"
constexpr u32 kMin = 1, kMax = 10, kDefault = 5;

bool sFlickOnly = true;
u32  sSense = kDefault;

// 何ドット動かしたらフリックにするか。普通のフリックは 20 ドットより大きく動くので、低い側を広く取らないと違いが分からない。
// 一番下の段のキーは下に 38 ドットしか動かせないので、32 まで
void Use() {
    static const int dots[kMax] = {32, 27, 22, 17, 12, 10, 8, 6, 4, 2};
    JpFlickDistance = dots[sSense - 1];
}

void Load() {
    u32 d[3] = {};
    File f;
    if (File::Open(f, kFile, File::READ) != 0) return;
    if (f.GetSize() == sizeof(d) && f.Read(d, sizeof(d)) == 0 && d[0] == kMagic && d[1] <= 1 && d[2] >= kMin && d[2] <= kMax) {
        sFlickOnly = d[1] != 0;
        sSense = d[2];
    }
    f.Close();
}

void Save() {
    const u32 d[3] = {kMagic, sFlickOnly, sSense};
    File f;
    bool ok = false;
    if (File::Open(f, kFile, File::RWC | File::TRUNCATE) == 0) {
        ok = f.Write(d, sizeof(d)) == 0;
        f.Flush();
        f.Close();
    }
    if (!ok) MessageBox("エラー", "キーボードの設定を保存できませんでした。")();
}

void ShowValues(MenuEntry *only, MenuEntry *sense) {
    if (only) SetEntrySuffix(only, sFlickOnly ? "ON" : "OFF");
    if (sense) SetEntrySuffix(sense, Cyan(std::to_string(sSense)));
}

void FlickOnlyMenu(MenuEntry *e) {
    sFlickOnly = !sFlickOnly;
    ShowValues(e, nullptr);
    Save();
}

void FlickSenseMenu(MenuEntry *e) {
    Keyboard kb("フリックの感度（1〜10）\n大きいほど、少し動かすだけで入る\n最初は5");
    kb.IsHexadecimal(false);
    u32 v = sSense;
    if (kb.Open(v, v) < 0) return;
    sSense = v < kMin ? kMin : v > kMax ? kMax : v;
    Use();
    ShowValues(nullptr, e);
    Save();
}

} // namespace

MenuFolder *MakeKeyboardFolder() {
    Load();
    Use();
    JpFlickTapCycle = [] { return !sFlickOnly; };
    MenuFolder *f = new MenuFolder("キーボード設定");
    MenuEntry *only = new MenuEntry("フリック入力のみ", nullptr, FlickOnlyMenu);
    MenuEntry *sense = new MenuEntry("フリック感度調整", nullptr, FlickSenseMenu, "1〜10、整数のみ");
    ShowValues(only, sense);
    *f += only;
    *f += sense;
    return f;
}
} // namespace SW
