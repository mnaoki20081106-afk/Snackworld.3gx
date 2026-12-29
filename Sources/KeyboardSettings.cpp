// C++20 / KeyboardSettings.cpp / CTRPF 3gx / Snack World — 「設定 > キーボード設定」（ctrpf/source/JpKeyboard.cpp の動きを変える）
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

// 感度 1 = 20 ドット、5 = 12 ドット（元の値）、10 = 2 ドット
void Use() { JpFlickDistance = 22 - 2 * static_cast<int>(sSense); }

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
    MenuEntry *only = new MenuEntry("フリック入力のみ", nullptr, FlickOnlyMenu,
        "文字入力の、かなのキーの動き。A（⚙️）で切り替え。\n"
        "ON: 「あ」を2回タップすると「ああ」\n"
        "OFF: 「あ」を2回タップすると「い」\n"
        "（1秒ほど待つと、同じ文字を続けられる）");
    MenuEntry *sense = new MenuEntry("フリック感度調整", nullptr, FlickSenseMenu, "フリックの感度を調整できる");
    ShowValues(only, sense);
    *f += only;
    *f += sense;
    return f;
}
} // namespace SW
