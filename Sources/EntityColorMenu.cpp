// C++20 / EntityColorMenu.cpp / CTRPF 3gx / Snack World — 「移動・映像 > モデル」のエンティティ色変更と地形・街色変更のメニュー（染める処理は EntityColor.cpp）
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

struct DyeMenu {
    void (*set)(bool on, u8 r, u8 g, u8 b);
    GamingUse gaming;
    MenuEntry *now = nullptr;        // 染めている項目。1 つだけ ON になる
    std::vector<MenuEntry *> dyes = {};   // 全部の項目
    MenuEntry *checked = nullptr;    // 一覧で最後に ON にした項目
    Color picked = Color(0xFF, 0xFF, 0xFF);
};
DyeMenu sEntity{SetEntityColor, GamingUse::Entity}, sTerrain{SetTerrainColor, GamingUse::Terrain};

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

void Run(DyeMenu &m, MenuEntry *e, const Color &c) {
    if (e->IsActivated()) {
        if (m.now != e && m.now != nullptr)
            m.now->Disable();
        m.now = e;
        m.set(true, c.r, c.g, c.b);
    } else if (m.now == e) {
        m.now = nullptr;
        m.set(false, 0, 0, 0);
    }
}

template <DyeMenu &M> void DyeFunc(MenuEntry *e) { Run(M, e, reinterpret_cast<const Dye *>(e->GetArg())->color); }
template <DyeMenu &M> void GamingFunc(MenuEntry *e) { Run(M, e, Rainbow(M.gaming)); }
template <DyeMenu &M> void GamingMenu(MenuEntry *) { GamingSpeedMenu(M.gaming); }
template <DyeMenu &M> void PickedFunc(MenuEntry *e) { Run(M, e, M.picked); }
template <DyeMenu &M> void PickedMenu(MenuEntry *e) {
    if (!PickColor(M.picked))
        return;
    e->Name() = Colored(M.picked, "手入力");
    SetGearConfigured(e);
}

// 今 ON にした物だけを残す
void KeepOne(DyeMenu &m) {
    for (MenuEntry *e : m.dyes)
        if (e != m.checked && e->IsActivated()) {
            m.checked = e;
            for (MenuEntry *o : m.dyes)
                if (o != e && o->IsActivated()) o->Disable();
            break;
        }
}

template <DyeMenu &M> MenuFolder *MakeFolder(const char *name, const char *note) {
    MenuFolder *f = new MenuFolder(name, note);
    for (const Dye &d : kDyes) {
        MenuEntry *e = new MenuEntry(Colored(d.color, d.name), DyeFunc<M>);
        e->SetArg(const_cast<Dye *>(&d));
        *f += e;
        M.dyes.push_back(e);
    }
    MenuEntry *gaming = new MenuEntry("ゲーミング", GamingFunc<M>, GamingMenu<M>, "色が虹色に変わり続ける。速さは設定から");
    *f += gaming;
    MenuEntry *picked = AsGearCheck(new MenuEntry(Colored(M.picked, "手入力"), PickedFunc<M>, PickedMenu<M>, "歯車で好きな色を決めてから、ON にする"));
    *f += picked;
    M.dyes.push_back(gaming);
    M.dyes.push_back(picked);
    return f;
}

} // namespace

void EntityColorTick() {
    KeepOne(sEntity);
    KeepOne(sTerrain);
}

MenuFolder *MakeEntityColorFolder() { return MakeFolder<sEntity>("エンティティ色変更", "全てのエンティティの色を変える"); }
MenuFolder *MakeTerrainColorFolder() { return MakeFolder<sTerrain>("地形・街色変更", "街の建物や地面、構造物の色を変える"); }
} // namespace SW
