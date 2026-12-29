// C++20 / EntityColorMenu.cpp / CTRPF 3gx / Snack World — 「移動・映像 > モデル > エンティティ色変更」のメニュー（染める処理は EntityColor.cpp）
#include "EntityColor.hpp"
#include "MenuStyle.hpp"
#include "ThemeColors.hpp"
#include <algorithm>
#include <vector>

namespace SW {
using namespace CTRPluginFramework;
namespace {

struct Dye { const char *name; Color color; };
const Dye kDyes[] = {
    {"赤", Color(0xFF, 0x20, 0x20)},     {"橙", Color(0xFF, 0x60, 0x10)},   {"オレンジ", Color(0xFF, 0xA0, 0x10)},
    {"黄緑", Color(0xA0, 0xFF, 0x20)},   {"緑", Color(0x10, 0xC0, 0x20)},   {"青緑", Color(0x10, 0xC0, 0xA0)},
    {"水色", Color(0x60, 0xD8, 0xFF)},   {"青", Color(0x20, 0x50, 0xFF)},   {"紫", Color(0xA0, 0x40, 0xFF)},
    {"ピンク", Color(0xFF, 0x70, 0xC0)}, {"茶色", Color(0x90, 0x50, 0x20)}, {"黒", Color(0x10, 0x10, 0x10)}};

MenuEntry *sNow = nullptr;      // 染めている項目。1 つだけ ON になる
MenuEntry *sGamingDye = nullptr;
std::vector<MenuEntry *> sDyes;  // 全部の項目
MenuEntry *sChecked = nullptr;   // 一覧で最後に ON にした項目
Color      sPicked(0xFF, 0xFF, 0xFF);

// 名前を、実際に染める色で書く。背景も黒いので、暗すぎる色は読める明るさまで上げる
std::string Colored(Color c, const char *name) {
    const int top = std::max({c.r, c.g, c.b});
    if (top < 0x80) {
        const auto up = [&](u8 v) { return u8(top < 8 ? 0x80 : v * 0x80 / top); };
        c = Color(up(c.r), up(c.g), up(c.b));
    }
    const auto part = [](u8 v) { return std::max<u8>(v, 0x10); };     // 0 は文字列の終わり、0x0A は改行になる
    return (Color(part(c.r), part(c.g), part(c.b)) << std::string(name)) + "\x18";
}

void Run(MenuEntry *e, const Color &c) {
    if (e->IsActivated()) {
        if (sNow != e && sNow != nullptr)
            sNow->Disable();
        sNow = e;
        SetEntityColor(true, c.r, c.g, c.b);
    } else if (sNow == e) {
        sNow = nullptr;
        SetEntityColor(false, 0, 0, 0);
    }
}

void DyeFunc(MenuEntry *e) { Run(e, reinterpret_cast<const Dye *>(e->GetArg())->color); }
void GamingFunc(MenuEntry *e) { Run(e, Rainbow(255)); }
void PickedFunc(MenuEntry *e) { Run(e, sPicked); }
void PickedMenu(MenuEntry *e) {
    if (!PickColor(sPicked))
        return;
    e->Name() = Colored(sPicked, "手入力");
    SetGearConfigured(e);
}

} // namespace

void EntityColorTick() {
    if (sGamingDye == nullptr)
        return;
    std::string &name = sGamingDye->Name();     // 先頭の 0x1B の後の色 3 バイトだけを替える（毎フレーム作り直さない）
    if (name.size() > 4 && name[0] == 0x1B) {
        const Color c = Rainbow(255);
        name[1] = c.r, name[2] = c.g, name[3] = c.b;    // Rainbow の色はどれも 0x10 より大きい
    }
    // 今 ON にした物だけを残す
    for (MenuEntry *e : sDyes)
        if (e != sChecked && e->IsActivated()) {
            sChecked = e;
            for (MenuEntry *o : sDyes)
                if (o != e && o->IsActivated()) o->Disable();
            break;
        }
}

MenuFolder *MakeEntityColorFolder() {
    MenuFolder *f = new MenuFolder("エンティティ色変更", "全てのエンティティの色を変える");
    for (const Dye &d : kDyes) {
        MenuEntry *e = new MenuEntry(Colored(d.color, d.name), DyeFunc);
        e->SetArg(const_cast<Dye *>(&d));
        *f += e;
        sDyes.push_back(e);
    }
    *f += sGamingDye = new MenuEntry(Colored(Color(0xFF, 0x3C, 0x3C), "ゲーミング"), GamingFunc, "色が虹色に変わり続ける");
    MenuEntry *picked = AsGearCheck(new MenuEntry(Colored(sPicked, "手入力"), PickedFunc, PickedMenu, "歯車で好きな色を決めてから、ON にする"));
    *f += picked;
    sDyes.push_back(sGamingDye);
    sDyes.push_back(picked);
    return f;
}
} // namespace SW
