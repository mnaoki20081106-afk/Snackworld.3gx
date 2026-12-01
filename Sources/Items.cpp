// C++20 / Items.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — アイテムフォルダ
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include <string>
#include <vector>

namespace SW {
using namespace CTRPluginFramework;

namespace {

// ---- 値と場所（Update 版 code.bin / AR コード由来） ----
namespace item {
    constexpr u32 MoneyMax     = 99999999;        // 0x44A7FC の上限リテラル 0x5F5E0FF
    constexpr u32 CountMax     = 999;
    constexpr u32 CpMax        = 999999;          // 0x3F5938 / 0x3F5970 の上限リテラル 0xF423F
    constexpr u32 CpGlobal     = 0x00804CF8;      // [[G]+0x10]+0x84 = CP（0x4851D4: ldr r0,=0x804CF8; ldr r0,[r0]; ldr r0,[r0,#0x10]; bl 0x3F5938）
    constexpr u32 CpOffset     = 0x84;
    // 増減の命令（ここを差し替えて「減らない / 使用後 ○○」にする）
    constexpr u32 MoneySite    = 0x0044A80C;      // adds r1,r1,r2   (r1 = 増減, r2 = 今の額)   関数は push {r4,lr} なので BL 可
    constexpr u32 MoneyOrig    = 0xE0911002;
    constexpr u32 ItemSite     = 0x005151E4;      // sub r1,r1,r7    (r1 = 今の個数, r7 = 使う数)  関数は pop {..,pc} なので BL 可
    constexpr u32 ItemOrig     = 0xE0411007;
    constexpr u32 CpSite       = 0x003F5944;      // adds r2,r2,r1   (r2 = 今の CP, r1 = 増減)    葉関数（bx lr）なので B で行って B で戻る
    constexpr u32 CpOrig       = 0xE0922001;
    constexpr u32 CpResume     = 0x003F5948;
}


u32 ReadCpObj() {
    u32 g = 0, obj = 0;
    if (!Process::Read32(item::CpGlobal, g) || g < 0x08000000 || g >= 0x40000000) return 0;
    if (!Process::Read32(g + 0x10, obj) || obj < 0x08000000 || obj >= 0x40000000) return 0;
    return obj;
}

void WriteMoney(u32 v)     { Process::Write32(Addr::Money, v); }
void WriteItems(u32 v)     { for (u32 i = 0; i < 0x4D; i++) Process::Write32(Addr::Items + i * 0x10, v); }
void WriteMaterials(u32 v) { for (u32 i = 0; i < 0xDF; i++) Process::Write16(Addr::Materials + i * 0x10, static_cast<u16>(v)); }
void WriteCp(u32 v)        { if (u32 o = ReadCpObj()) Process::Write32(o + item::CpOffset, v); }

bool AskNumber(const std::string &title, u32 maxV, u32 &v) {
    Keyboard kb(title + "（0〜" + std::to_string(maxV) + "）");
    kb.IsHexadecimal(false);
    u32 x = v;
    if (kb.Open(x, v) < 0) return false;
    v = x > maxV ? maxV : x;
    return true;
}

// ---- ⚙️ 値を書き続けるエントリ ----
struct ValueArg {
    void (*write)(u32);
    u32 value, maxV;
    std::string title, unit;
};

void ValueFunc(MenuEntry *e) {
    if (!IsSupportedBuild() || !e->IsActivated()) return;
    auto *a = reinterpret_cast<ValueArg *>(e->GetArg());
    a->write(a->value);
}

void ValueMenu(MenuEntry *e) {
    auto *a = reinterpret_cast<ValueArg *>(e->GetArg());
    if (AskNumber(a->title, a->maxV, a->value)) SetEntrySuffix(e, std::to_string(a->value) + a->unit);
}

MenuEntry *MakeValueEntry(const std::string &name, void (*write)(u32), u32 def, u32 maxV, const std::string &unit,
                          const std::string &note) {
    MenuEntry *e = new MenuEntry(name, ValueFunc, ValueMenu, note);
    e->SetArg(new ValueArg{write, def, maxV, name, unit});
    SetEntrySuffix(e, std::to_string(def) + unit);
    return e;
}

// ---- 全部MAX ----
void AllMax(MenuEntry *e) {
    if (!IsSupportedBuild() || !e->IsActivated()) return;
    WriteMoney(item::MoneyMax);
    WriteItems(item::CountMax);
    WriteMaterials(item::CountMax);
    WriteCp(item::CpMax);
}

// ---- 増減命令の差し替え（同じ場所を使うエントリは 1 つだけ ON） ----
struct SiteGroup {
    u32 site, orig;
    MenuEntry *owner;
};

struct SiteMode {
    SiteGroup *g;
    u32 cave;                 // 0 = ケーブなし（site に direct を書く）
    std::vector<u32> body;    // ケーブの中身
    int valueIdx;             // body の中の値の位置（-1 = なし）
    u32 maxV;
    u32 direct;               // cave == 0 のとき site に書く命令
    bool viaB;                // true = B で飛ぶ（葉関数）、false = BL
    std::string title, unit;
};

void ApplyMode(SiteMode *m) {
    if (m->cave) {
        for (size_t i = 0; i < m->body.size(); ++i) Process::Patch(m->cave + i * 4, m->body[i]);
        Process::Patch(m->g->site, m->viaB ? MakeB(m->g->site, m->cave) : MakeBL(m->g->site, m->cave));
    } else {
        Process::Patch(m->g->site, m->direct);
    }
}

void SiteModeFunc(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    auto *m = reinterpret_cast<SiteMode *>(e->GetArg());
    SiteGroup *g = m->g;
    if (e->IsActivated()) {
        if (g->owner != e) {
            MenuEntry *prev = g->owner;
            g->owner = e;
            ApplyMode(m);                     // 同じ場所を上書きするので、前の持ち主は OFF にするだけ
            if (prev && prev->IsActivated()) prev->Disable();
        }
    } else if (g->owner == e) {
        Process::Patch(g->site, g->orig);
        g->owner = nullptr;
    }
}

void SiteModeMenu(MenuEntry *e) {
    auto *m = reinterpret_cast<SiteMode *>(e->GetArg());
    if (m->valueIdx < 0) return;
    u32 v = m->body[m->valueIdx];
    if (!AskNumber(m->title, m->maxV, v)) return;
    m->body[m->valueIdx] = v;
    SetEntrySuffix(e, std::to_string(v) + m->unit);
    if (m->g->owner == e) Process::Patch(m->cave + m->valueIdx * 4, v);   // ON 中ならケーブの値だけ書き換え
}

MenuEntry *MakeSiteMode(const std::string &name, SiteGroup *g, std::vector<u32> body, int valueIdx, u32 maxV,
                        bool viaB, const std::string &unit, const std::string &note, u32 direct = 0) {
    auto *m = new SiteMode{g, 0, std::move(body), valueIdx, maxV, direct, viaB, name, unit};
    if (!m->body.empty()) m->cave = AllocHookCave(m->body.size() * 4);
    MenuEntry *e = valueIdx >= 0 ? new MenuEntry(name, SiteModeFunc, SiteModeMenu, note)
                                 : new MenuEntry(name, SiteModeFunc, note);
    e->SetArg(m);
    if (valueIdx >= 0) SetEntrySuffix(e, std::to_string(m->body[valueIdx]) + unit);
    return e;
}

SiteGroup sMoneySite{item::MoneySite, item::MoneyOrig, nullptr};
SiteGroup sItemSite{item::ItemSite, item::ItemOrig, nullptr};
SiteGroup sCpSite{item::CpSite, item::CpOrig, nullptr};

} // namespace

// 説明文（note）に「個」「数」を入れない: CTRPF 0.7.4 の説明文の折り返し（TextBox::_GetTextInfos）が、「個」を含む説明文で
// メモリを使い切って abort する（実機: 説明文に「個数」がある 4 項目だけ、カーソルを合わせると毎回落ちた）。
// 名前の「個」（一覧の描画）は問題ない
void AddItemEntries(CTRPluginFramework::MenuFolder *f) {
    *f += new MenuEntry("全部MAX", AllMax, "ギラン 99999999・全アイテム 999・全素材 999・CP 999999 を書き続ける");

    // ---- ギラン ----
    *f += MakeValueEntry("ギラン数変更", WriteMoney, item::MoneyMax, item::MoneyMax, "", "ON の間この額にする。額は歯車から");
    *f += MakeSiteMode("ギラン使用後○○", &sMoneySite,
                       {0xE59F1004,            // ldr  r1,[pc,#4]   増減のかわりに設定値
                        0xE1B01001,            // movs r1,r1        後の bmi 用にフラグを立てる（元は adds）
                        0xE12FFF1E,            // bx   lr
                        item::MoneyMax},
                       3, item::MoneyMax, false, "", "ギランが増減したあと、この額になる。額は歯車から。減らない とは同時に使えない");
    *f += MakeSiteMode("ギラン減らない", &sMoneySite,
                       {0xE3510000,            // cmp   r1,#0
                        0xB3A01000,            // movlt r1,#0       減る分は 0 にする
                        0xE0911002,            // adds  r1,r1,r2    元の命令
                        0xE12FFF1E},           // bx    lr
                       -1, 0, false, "", "増える分はそのまま、減る分は無視。使用後○○ とは同時に使えない");

    // ---- アイテム / 素材 ----
    *f += MakeValueEntry("全アイテム数変更", WriteItems, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    *f += MakeValueEntry("全素材数変更", WriteMaterials, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    *f += MakeSiteMode("アイテム使用後○○個", &sItemSite,
                       {0xE59F1000,            // ldr r1,[pc,#0]    使った後の個数 = 設定値
                        0xE12FFF1E,            // bx  lr
                        item::CountMax},
                       2, item::CountMax, false, "個", "使ったあとこの値になる。値は歯車から。減らない とは同時に使えない");
    *f += MakeSiteMode("アイテム減らない", &sItemSite, {}, -1, 0, false, "", "使っても減らない。使用後 とは同時に使えない",
                       0xE1A01001);            // mov r1,r1

    // ---- カルボナーラポイント ----
    *f += MakeValueEntry("カルボナーラポイント(CP)変更", WriteCp, item::CpMax, item::CpMax, "", "ON の間この CP にする。値は歯車から");
    MenuEntry *cpUse = MakeSiteMode("カルボナーラポイント使用後○○", &sCpSite,
                       {0xE59F2004,            // ldr  r2,[pc,#4]   増減後の CP = 設定値
                        0xE1B02002,            // movs r2,r2        後の movmi / bmi 用（元は adds）
                        0,                     // b    0x3F5948（下で埋める）
                        item::CpMax},
                       3, item::CpMax, true, "", "CP が増減したあと、この値になる。値は歯車から。減らない とは同時に使えない");
    {
        auto *m = reinterpret_cast<SiteMode *>(cpUse->GetArg());
        m->body[2] = MakeB(m->cave + 8, item::CpResume);
    }
    *f += cpUse;
    MenuEntry *cpKeep = MakeSiteMode("カルボナーラポイント減らない", &sCpSite,
                       {0xE3510000,            // cmp   r1,#0
                        0xB3A01000,            // movlt r1,#0
                        0xE0922001,            // adds  r2,r2,r1   元の命令
                        0},                    // b     0x3F5948（下で埋める）
                       -1, 0, true, "", "増える分はそのまま、減る分は無視。使用後○○ とは同時に使えない");
    {
        auto *m = reinterpret_cast<SiteMode *>(cpKeep->GetArg());
        m->body[3] = MakeB(m->cave + 12, item::CpResume);
    }
    *f += cpKeep;
}

} // namespace SW
