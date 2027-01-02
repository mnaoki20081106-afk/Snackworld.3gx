// C++ / FashionEditor.cpp / CTRPF 3gx / Snack World Update build — 防具の編集 / 一覧 / 一括
#include "FashionEditor.hpp"
#include "EditorCommon.hpp"
#include "FashionData.hpp"
#include "GridPicker.hpp"
#include "JaraSearch.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace CTRPluginFramework;

namespace sw {

namespace {

// fashion.csv: id,部位,名前,印 の後の列
namespace fcol { constexpr int Rare = 0, Yomi = 1, Snap = 2, Brand = 3, BrandName = 4, Type = 6, Style = 7; }

constexpr size_t kNeed = 800u * 1024;     // 表 + 下画面 150 KB + 絵 約 200 KB + 作業分
const char *const kTabs[] = { "すべて", "あたま", "からだ", "アクセサリー" };
GridState g_changeState, g_ownedState, g_getState;

const TableEntry *FE(u32 id) { return Assets().fashion.Find(id); }
std::string NameOf(u32 id) { const TableEntry *e = FE(id); return e ? std::string(e->name) : "未登録 " + Hex8(id); }
const char *PartName(u32 cat) { return fashion::IsCat(cat) ? kTabs[cat - fashion::CatFirst + 1] : "?"; }
u32 CatOfId(u32 id) { return fashion::CatOfType((u32)ExtraInt(FE(id), fcol::Type)); }

void DrawIcon(Canvas &c, u32 id, int x, int y)
{
    const Sprite *s = Assets().fashionIcons.Get(Hex8(id));
    if (s) c.Blit(s, x, y);
    else { c.Disc(x + 22, y + 22, 19, { 90, 90, 96 }); c.TextC({ x, y, 44, 44 }, "?", pal::Text); }
}

std::vector<std::pair<std::string, std::string>> KindRows(u32 id)
{
    const TableEntry *e = FE(id);
    const int r = ExtraInt(e, fcol::Rare, -1);
    auto str = [&](int c) { const std::string s = ExtraStr(e, c); return s.empty() ? std::string("-") : s; };
    return {
        { "名前", NameOf(id) },
        { "部位", e ? std::string(e->category) : "-" },
        { "レア度", r >= 0 ? RarityName(r) : "-" },
        { "ブランド", str(fcol::BrandName) },
        { "系統", str(fcol::Style) },
        { "図鑑No.", str(fcol::Snap) },
    };
}

std::vector<std::pair<std::string, std::string>> SlotRows(const FashionSlot &s, const JaraColors &cols)
{
    std::string open, next = "-";
    for (u32 i = 0; i < cols.count; ++i) {
        if (cols.count == 1 || s.Level() >= i + 1) open += std::string(open.empty() ? "" : "・") + ColorName(cols.id[i]);
        else if (next == "-") next = "Lv" + std::to_string(i + 1) + " " + ColorName(cols.id[i]);
    }
    auto rows = KindRows(s.id);
    rows.push_back({ "ぼうぐレベル", std::to_string(s.Level()) });
    rows.push_back({ "テーマカラー", ColorName(s.color) });
    rows.push_back({ "解放済み色", open.empty() ? "-" : open });
    rows.push_back({ "次の解放", next });
    return rows;
}

// 並べ替え: 0 番号 1 ブランド 2 レア 3 系統 4 名前。同じなら部位 → 図鑑No
bool Less(u32 a, u32 b, int sort)
{
    const TableEntry *x = FE(a), *y = FE(b);
    auto num = [&](int c, bool desc, int &r) {
        const int p = ExtraInt(x, c, 999), q = ExtraInt(y, c, 999);
        r = p == q ? 0 : (p < q) != desc ? 1 : -1;
        return r != 0;
    };
    int r = 0;
    if (sort == 1 && num(fcol::Brand, false, r)) return r > 0;
    if (sort == 2 && num(fcol::Rare, true, r)) return r > 0;
    if (sort == 3 || sort == 4) {
        const int c = sort == 3 ? fcol::Style : fcol::Yomi;
        const std::string p = FoldYomi(ExtraStr(x, c)), q = FoldYomi(ExtraStr(y, c));
        if (p != q) return p < q;
    }
    if (num(fcol::Type, false, r) || num(fcol::Snap, false, r)) return r > 0;
    return a < b;
}

std::string SearchText(u32 id)
{
    const TableEntry *e = FE(id);
    if (!e) return FoldForSearch("未登録 " + Hex8(id));
    std::string s = e->name + " " + ExtraStr(e, fcol::Yomi);
    return FoldForSearch(s + " " + std::string(e->category) + " " + ExtraStr(e, fcol::BrandName) + " " + ExtraStr(e, fcol::Style)
                         + " " + Hex8(id));
}

GridSpec BaseSpec(const std::string &title, const std::string &from, const std::string &unit)
{
    GridSpec sp;
    sp.title = title;
    sp.unit = unit;
    sp.subBar = true;
    sp.fromName = from;
    sp.tabs.assign(std::begin(kTabs), std::end(kTabs));
    sp.sorts = { "番号順", "ブランド順", "レア順", "系統順", "名前順" };
    sp.third = "B閉じる";
    return sp;
}

// 種類の一覧。cat = 変更元の部位（0 = 入手用で、どの部位でも選べる）
bool PickKind(const FashionAccess &acc, u32 cat, u32 current, GridState &st, u32 &out)
{
    std::vector<MasterRec> master;
    acc.ListMaster(master);
    std::vector<GridCell> cells;
    for (const TableEntry &e : Assets().fashion.All()) {
        bool live = false;
        for (const MasterRec &m : master) if (m.id == e.id) { live = true; break; }
        if (!live) continue;                                   // 実行中のゲームに無い物は出さない
        GridCell g;
        g.id = e.id;
        g.search = SearchText(e.id);
        cells.push_back(g);
    }
    if (cells.empty()) { UiMessage("一覧を読めません。\n「3gxを更新」で入れ直してください"); return false; }
    GridSpec sp = BaseSpec(cat ? "種類変更：変更先を選ぶ" : "指定服入手：入手する物を選ぶ", cat ? NameOf(current) : "入手", "種");
    GridHooks hk;
    hk.drawCell = [](Canvas &c, const GridCell &g, int x, int y) { DrawIcon(c, g.id, x, y); };
    hk.less = [](const GridCell &a, const GridCell &b, int s) { return Less(a.id, b.id, s); };
    hk.inTab = [](const GridCell &g, int tab) { return tab == 0 || (int)(CatOfId(g.id) - fashion::CatFirst) + 1 == tab; };
    hk.name = [](const GridCell &g) { return NameOf(g.id); };
    hk.drawTop = [](Canvas &top, const GridCell *g, int) { if (g) DrawTopRows(top, KindRows(g->id)); };
    if (cat) st.tab = (int)(cat - fashion::CatFirst) + 1;
    for (;;) {
        const GridResult r = RunGrid(sp, hk, cells, st, current);
        if (r.kind != GridResult::Picked) return false;
        if (cat && CatOfId(r.id) != cat) {                     // 所持品の入れ物が部位ごとに別なので、またげない
            UiMessage(std::string("これは「") + PartName(CatOfId(r.id)) + "」です。\n変更できるのは「" + PartName(cat) + "」だけです。");
            current = r.id;
            continue;
        }
        out = r.id;
        return true;
    }
}

int PickOwned(const std::vector<FashionSlot> &owned, u32 start)
{
    std::vector<GridCell> cells;
    for (size_t i = 0; i < owned.size(); ++i) {
        GridCell g;
        g.id = owned[i].handle;
        g.ref = (int)i;
        g.search = SearchText(owned[i].id);
        cells.push_back(g);
    }
    GridSpec sp = BaseSpec("所持ファッション：編集する物を選ぶ", "編集", "個");
    sp.header = pal::HeadBlue;
    sp.cursor = { 70, 140, 235 };
    GridHooks hk;
    hk.drawCell = [&](Canvas &c, const GridCell &g, int x, int y) {
        DrawIcon(c, owned[g.ref].id, x, y);
        const std::string lv = "Lv" + std::to_string(owned[g.ref].Level());
        c.Tiny(x + 43 - Canvas::TinyWidth(lv), y + 36, lv, { 255, 255, 255 }, { 30, 30, 34 });
    };
    hk.less = [&](const GridCell &a, const GridCell &b, int s) {
        const u32 x = owned[a.ref].id, y = owned[b.ref].id;
        return x != y ? Less(x, y, s) : a.id < b.id;
    };
    hk.inTab = [&](const GridCell &g, int tab) { return tab == 0 || (int)(owned[g.ref].Cat() - fashion::CatFirst) + 1 == tab; };
    hk.name = [&](const GridCell &g) { return NameOf(owned[g.ref].id); };
    hk.drawTop = [&](Canvas &top, const GridCell *g, int) {
        if (!g) return;
        auto rows = KindRows(owned[g->ref].id);
        rows.push_back({ "ぼうぐレベル", std::to_string(owned[g->ref].Level()) });
        rows.push_back({ "テーマカラー", ColorName(owned[g->ref].color) });
        DrawTopRows(top, rows);
    };
    const GridResult r = RunGrid(sp, hk, cells, g_ownedState, start);
    return r.kind == GridResult::Picked ? cells[r.index].ref : -1;
}

// ---------------- 編集画面 ----------------

enum Focus { FChange, FLevel1, FRevert = FLevel1 + (int)fashion::MaxLevel, FSave, FClose, FColor1 };

void EditFashion(FashionAccess &acc, FashionSlot s)
{
    const FashionSlot opened = s;
    FashionSlot saved = s;
    JaraColors cols;
    std::vector<Rect> R;
    auto layout = [&]() {                                       // 色の数は種類で変わる（アクセサリーは 1 つ）
        acc.ReadColors(s.id, cols);
        R.assign(FColor1 + cols.count, Rect{});
        R[FChange] = { 206, 63, 104, 21 };
        for (u32 i = 0; i < fashion::MaxLevel; ++i) R[FLevel1 + i] = { 17 + (int)i * 58, 103, 54, 21 };
        for (u32 i = 0; i < cols.count; ++i) R[FColor1 + i] = { 17 + (int)i * 58, 148, 54, 46 };
        R[FRevert] = { 12, 211, 145, 21 };
        R[FSave] = { 163, 211, 147, 21 };
        R[FClose] = { 288, 8, 21, 19 };
    };
    layout();
    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    int focus = FChange;
    auto setLevel = [&](int lv) {
        s.SetLevel((u32)std::max(1, std::min(lv, (int)fashion::MaxLevel)));
        FixColor(s, cols);
    };

    for (;;) {
        const Input in = Input::Poll();
        int act = -1;
        const int before = focus;
        if (in.pressed & Key::DPadUp) focus = MoveFocus(R, focus, 0, -1);
        if (in.pressed & Key::DPadDown) focus = MoveFocus(R, focus, 0, 1);
        if (in.pressed & Key::DPadLeft) focus = MoveFocus(R, focus, -1, 0);
        if (in.pressed & Key::DPadRight) focus = MoveFocus(R, focus, 1, 0);
        if (in.pressed & Key::A) act = focus;
        if (in.pressed & Key::B) act = FClose;
        if (in.pressed & (Key::L | Key::R)) { setLevel((int)s.Level() + ((in.pressed & Key::R) ? 1 : -1)); rd.Mark(); }
        if (in.tap) for (int i = 0; i < (int)R.size(); ++i) if (R[i].Hit(in.tx, in.ty)) act = focus = i;
        if (focus != before) rd.Mark();

        if (act >= FLevel1 && act < FRevert) setLevel(act - FLevel1 + 1);
        else if (act >= FColor1) {
            const u32 step = (u32)(act - FColor1);
            if (cols.count > 1 && s.Level() < step + 1) s.SetLevel(step + 1);   // まだの色は、解放されるレベルまで上げる
            s.color = cols.id[step];
        } else if (act == FChange) {
            u32 v = 0;
            if (PickKind(acc, s.Cat(), s.id, g_changeState, v) && v != s.id) {
                const int step = std::max(0, cols.StepOf(s.color));
                s.id = v;
                layout();
                if (cols.count) s.color = cols.id[std::min<u32>((u32)step, cols.count - 1)];   // 同じ段の色にする
                FixColor(s, cols);
            }
        } else if (act == FRevert) {
            s = opened;
            layout();
        } else if (act == FSave) {
            MasterRec m;
            if (!acc.FindMaster(s.id, m)) UiMessage("この種類はゲームのデータに無いので保存しません");
            else if (!acc.Refresh() || !acc.Write(s, saved)) { UiMessage("書き込み失敗\n(持ち物が変わった可能性があります)"); return; }
            else { saved = s; UiMessage("保存しました"); }
        } else if (act == FClose) {
            if (s.Same(saved) || UiMessage("保存していない変更があります。\n破棄して閉じますか？", true)) return;
        }
        if (act >= 0) rd.Mark();
        if (!rd.Need()) { EndFrame(); continue; }

        // ---------- 下画面 ----------
        const TableEntry *e = FE(s.id);
        const int rare = ExtraInt(e, fcol::Rare, -1);
        DrawWindow(bot);
        DrawTitle(bot, "ファッション編集", 140);
        if (!s.Same(saved)) bot.Text(218, 9, "*未保存", pal::Unsaved);
        DrawCloseBox(bot, R[FClose]);
        bot.Box({ 11, 31, 53, 53 }, rare >= 0 ? RarityColor(rare) : pal::FrameGrey);
        DrawIcon(bot, s.id, 15, 35);
        bot.Text(72, 31, FitText(NameOf(s.id), 236), pal::Text);
        if (rare >= 0) bot.Text(72, 47, RarityName(rare), RarityColor(rare));
        bot.Text(72, 66, PartName(s.Cat()), pal::TextDim);
        DrawButton(bot, R[FChange], "種類変更");
        DrawGroup(bot, { 10, 94, 300, 36 }, "ぼうぐレベル");
        for (u32 i = 0; i < fashion::MaxLevel; ++i) {
            const Rect r = R[FLevel1 + i];
            if (s.Level() == i + 1) { bot.Fill(r, pal::HeadBlue); bot.TextC(r, std::to_string(i + 1), pal::BtnFill); }
            else DrawButton(bot, r, std::to_string(i + 1));
        }
        DrawGroup(bot, { 10, 139, 300, 62 }, "テーマカラー");
        for (u32 i = 0; i < cols.count; ++i) {
            const Rect r = R[FColor1 + i];
            const bool locked = cols.count > 1 && s.Level() < i + 1, now = cols.id[i] == s.color;
            bot.Fill(r, pal::CellFill);
            bot.Box(r, now ? pal::Green : pal::CellEdge);
            bot.Blit(Assets().parts.Get("tagS" + std::to_string(cols.id[i])), r.x + 3, r.y + 6, locked ? Canvas::Mode::Grey : Canvas::Mode::Normal);
            if (now) bot.TextC({ r.x, r.y + 24, r.w, 18 }, "使用中", pal::Green);
            else if (cols.count > 1) bot.TextC({ r.x, r.y + 24, r.w, 18 }, "Lv" + std::to_string(i + 1), locked ? pal::TextDim : pal::Text);
        }
        if (cols.count == 0) bot.Text(18, 160, "色データを読めません", { 232, 160, 30 });
        DrawButton(bot, R[FRevert], "元に戻す");
        DrawButton(bot, R[FSave], "保存");
        DrawFocus(bot, R[focus < (int)R.size() ? focus : (focus = FChange)]);
        bot.Present(OSD::GetBottomScreen());
        top.Clear(pal::Black);
        DrawTopRows(top, SlotRows(s, cols));
        top.Present(OSD::GetTopScreen());
        rd.Done();
        EndFrame();
    }
}

bool Begin()
{
    Assets().LoadFashion();
    if (Assets().fashion.Loaded()) return true;
    LoadingDone();
    MessageBox("fashion.csv が読めません\n「3gxを更新」で入れ直してください")();
    ReleaseEditorMemory();
    return false;
}

} // namespace

bool OpenFashionEditorAt(const CursorTarget &ct)
{
    FashionAccess acc;
    FashionSlot s;
    if (!acc.Refresh() || !acc.ReadHandle(ct.handle, s)) return false;
    if (!EnsureEditorMemory(kNeed)) return true;                 // 理由は表示済み
    const EditorOpen open;
    if (!Begin()) return true;
    EditFashion(acc, s);
    ReleaseEditorMemory();
    return true;
}

void OpenFashionEditorFromList()
{
    FashionAccess acc;
    std::vector<FashionSlot> owned;
    if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) { MessageBox("所持している防具が読めません")(); return; }
    if (!EnsureEditorMemory(kNeed)) return;
    const EditorOpen open;
    if (!Begin()) return;
    for (u32 last = 0;;) {
        const int i = PickOwned(owned, last);
        if (i < 0) break;
        last = owned[i].handle;
        EditFashion(acc, owned[i]);
        if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) break;
    }
    ReleaseEditorMemory();
}

int AskFashionLevel(const std::string &title)
{
    Keyboard kb(title, { "ぼうぐレベル 1", "ぼうぐレベル 2", "ぼうぐレベル 3", "ぼうぐレベル 4", "ぼうぐレベル 5" });
    return std::max(0, kb.Open() + 1);
}

void BulkFashionLevel()
{
    FashionAccess acc;
    std::vector<FashionSlot> owned;
    if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) { MessageBox("所持している防具が読めません")(); return; }
    const int v = AskFashionLevel("全ぼうぐレベル変更\nあたま・からだ・アクセサリー全部");
    if (v == 0) return;
    if (!MessageBox(Utils::Format("所持している防具 %u 個を\nぼうぐレベル %u にします。\nよろしいですか？", (unsigned)owned.size(), (unsigned)v),
                    DialogType::DialogYesNo)()) return;
    u32 done = 0, failed = 0;
    for (const FashionSlot &o : owned) {
        FashionSlot n = o;
        n.SetLevel((u32)v);
        if ((u32)v < o.Level()) {                                    // 下げた時だけ、未解放になる色を戻す
            JaraColors cols;
            acc.ReadColors(n.id, cols);
            FixColor(n, cols);
        }
        if (acc.Write(n, o)) ++done; else ++failed;
    }
    MessageBox(Utils::Format("ぼうぐレベルを変えました: %u 個", (unsigned)done)
               + (failed ? Utils::Format("\n（失敗 %u 個）", (unsigned)failed) : std::string()))();
}

bool PickFashionForGet(u32 current, u32 &out, std::string &name)
{
    if (!EnsureEditorMemory(kNeed)) return false;
    const EditorOpen open;
    if (!Begin()) return false;
    FashionAccess acc;
    acc.Refresh();
    const bool ok = PickKind(acc, 0, current, g_getState, out);
    if (ok) name = NameOf(out);
    ReleaseEditorMemory();
    return ok;
}

} // namespace sw
