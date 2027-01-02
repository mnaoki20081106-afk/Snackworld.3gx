// C++ / JaraEditor.cpp / CTRPF 3gx / Snack World Update build — jara edit / colour select / jara grids
#include "JaraEditor.hpp"
#include "EditorCommon.hpp"
#include "GridPicker.hpp"
#include "JaraData.hpp"
#include "JaraSearch.hpp"
#include "SwGame.hpp"
#include "SwHook.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace CTRPluginFramework;

namespace sw {

namespace {

GridState g_changeState;      // jara change grid: sort / tab / query kept between openings
GridState g_ownedState;

const char *const kTypeTabs[] = { "すべて", "ソード", "アックス", "スピア", "ボウ", "スタッフ", "ナイフ", "シールド",
                                  "コロン", "ドリンク", "その他" };

const TableEntry *JE(u32 id) { return Assets().t.jara.Find(id); }

// ---------------- shared jara drawing ----------------

void DrawJaraIcon(Canvas &c, u32 id, int x, int y)
{
    const Sprite *s = Assets().jaraIcons.Get(Hex8(id));
    if (s) c.Blit(s, x, y);
    else { c.Disc(x + 22, y + 22, 19, { 90, 90, 96 }); c.TextC({ x, y, 44, 44 }, "?", pal::Text); }
}

const Sprite *OrbFor(u32 limit)
{
    if (limit == 1) return Assets().parts.Get("orb1");
    if (limit >= 2) return Assets().parts.Get("orb2");
    return nullptr;
}

// header block shared by the edit and colour screens: icon box, name, rarity
void DrawJaraHeader(Canvas &c, u32 id)
{
    const TableEntry *e = JE(id);
    c.Box({ 9, 29, 47, 47 }, { 90, 89, 95 });
    DrawJaraIcon(c, id, 11, 31);
    c.Text(62, 30, FitText(e ? JaraDisplayName(e) : "未登録 " + Hex8(id), 220), pal::Text);
    const int r = ExtraInt(e, col::JRarIdx, -1);
    if (r >= 0) c.Text(62, 45, RarityName(r), RarityColor(r));
}

std::vector<std::pair<std::string, std::string>> JaraTopRows(const JaraRecord &r, const JaraColors &cols)
{
    EditorAssets &A = Assets();
    const TableEntry *e = JE(r.MasterId());
    const int rar = ExtraInt(e, col::JRarIdx, -1);
    std::string unlocked, next = "-";
    for (u32 i = 0; i < cols.count; ++i) {
        if (r.Level() >= i + 1) unlocked += std::string(unlocked.empty() ? "" : "・") + ColorName(cols.id[i]);
        else if (next == "-") next = "Lv" + std::to_string(i + 1) + " " + ColorName(cols.id[i]);
    }
    return {
        { "ジャラ", e ? JaraDisplayName(e) : "未登録 " + Hex8(r.MasterId()) },
        { "レア度", rar >= 0 ? RarityName(rar) : "-" },
        { "ジャラレベル", std::to_string(r.Level()) + (r.Limit() ? " (限界突破 " + std::to_string(r.Limit()) + ")" : "") },
        { "ジャラカラー", ColorName(r.ColorId()) },
        { "解放済み色", unlocked.empty() ? "-" : unlocked },
        { "次の解放", next },
        { "ジャラワザ", SkillName(r.Get32(map::Waza), A.t.waza, A.t.jbreak) },
        { "ジャラブレイク", SkillName(r.Get32(map::JaraBreak), A.t.jbreak, A.t.waza) },
        { "おまけパワー1", SkillName(r.Get32(map::Omake1), A.t.omake, A.t.omake) },
        { "おまけパワー2", SkillName(r.Get32(map::Omake2), A.t.omake, A.t.omake) },
    };
}

// ---------------- jara grids ----------------

std::string TypeOf(const TableEntry *e) { return ExtraStr(e, col::JType); }

bool JaraLess(u32 a, u32 b, int sort)
{
    const TableEntry *x = JE(a), *y = JE(b);
    const int sa = ExtraInt(x, col::JSnap), sb = ExtraInt(y, col::JSnap);
    auto bySnap = [&]() { return sa != sb ? sa < sb : a < b; };
    switch (sort) {
    case 1: { const int p = ExtraInt(x, col::JBrand, 99), q = ExtraInt(y, col::JBrand, 99); return p != q ? p < q : bySnap(); }
    case 2: { const int p = ExtraInt(x, col::JRarIdx), q = ExtraInt(y, col::JRarIdx); return p != q ? p > q : bySnap(); }
    case 3: {
        auto ti = [](const TableEntry *e) { for (int i = 1; i < 10; ++i) if (TypeOf(e) == kTypeTabs[i]) return i; return 10; };
        const int p = ti(x), q = ti(y); return p != q ? p < q : bySnap();
    }
    case 4: {
        const std::string p = FoldYomi(ExtraStr(x, col::JYomi)), q = FoldYomi(ExtraStr(y, col::JYomi));
        return p != q ? p < q : bySnap();
    }
    default: return bySnap();
    }
}

std::vector<std::pair<std::string, std::string>> JaraKindRows(u32 id)
{
    const TableEntry *e = JE(id);
    const int r = ExtraInt(e, col::JRarIdx, -1);
    const int no = ExtraInt(e, col::JSnap);
    return {
        { "ジャラ", e ? JaraDisplayName(e) : "未登録" },
        { "レア度", r >= 0 ? RarityName(r) : "-" },
        { "種類", e ? TypeOf(e) : "-" },
        { "ブランド", e ? ExtraStr(e, col::JBrandName) : "-" },
        { "図鑑No.", no ? std::to_string(no) : "図鑑外" },
        { "つよさ(推定)", e ? ExtraStr(e, col::JPower) : "-" },
        { "JP(推定)", e ? ExtraStr(e, col::JJp) : "-" },
        { "バスター", e ? ExtraStr(e, col::JBuster) : "-" },
        { "ID", Hex8(id) + (e && e->Unused() ? "  [没]" : "") + (e && e->flags.find("DLC") != std::string::npos ? "  [DLC]" : "") },
    };
}

// All kinds: jara.csv + live master DB entries the csv does not know.
// get = true: 「ジャラ入手」用（題名と、データに無い種類の扱いだけ違う）
bool PickJaraKind(const JaraAccess &acc, u32 current, u32 &out, bool get = false)
{
    std::vector<MasterRec> master;
    acc.ListMaster(master);
    auto inDb = [&](u32 id) { for (const MasterRec &m : master) if (m.id == id) return true; return false; };
    std::vector<GridCell> cells;
    for (const TableEntry &e : Assets().t.jara.All()) {
        GridCell g;
        g.id = e.id;
        g.search = FoldForSearch(e.name + " " + ExtraStr(&e, col::JYomi) + " " + TypeOf(&e) + " " + ExtraStr(&e, col::JBrandName)
                                 + " " + e.category + " " + Hex8(e.id));
        g.tail = ExtraInt(&e, col::JSnap) == 0 || e.Unused() || (!master.empty() && !inDb(e.id));
        cells.push_back(g);
    }
    for (const MasterRec &m : master)
        if (m.type == db::Weapon.type && !JE(m.id)) {
            GridCell g; g.id = m.id; g.tail = true; g.search = FoldForSearch(Hex8(m.id) + " 未登録"); cells.push_back(g);
        }
    GridSpec sp;
    sp.title = get ? "ジャラ入手：入手する種類を選ぶ" : "ジャラ変更：変更先の種類を選ぶ";
    sp.unit = "種";
    sp.subBar = true;
    sp.fromName = get ? std::string("入手") : JE(current) ? JaraDisplayName(JE(current)) : "未登録";
    sp.tabs.assign(std::begin(kTypeTabs), std::end(kTypeTabs));
    sp.sorts = { "番号順", "ブランド順", "レア順", "種類順", "名前順" };
    GridHooks hk;
    hk.drawCell = [](Canvas &c, const GridCell &g, int x, int y) { DrawJaraIcon(c, g.id, x, y); };
    hk.less = [](const GridCell &a, const GridCell &b, int s) { return JaraLess(a.id, b.id, s); };
    hk.inTab = [](const GridCell &g, int tab) {
        if (tab == 0) return true;
        const std::string t = TypeOf(JE(g.id));
        if (tab == 10) { for (int i = 1; i < 10; ++i) if (t == kTypeTabs[i]) return false; return true; }
        return t == kTypeTabs[tab];
    };
    hk.name = [](const GridCell &g) { return JE(g.id) ? JaraDisplayName(JE(g.id)) : "未登録 " + Hex8(g.id); };
    hk.drawTop = [](Canvas &top, const GridCell *g, int) { if (g) DrawTopRows(top, JaraKindRows(g->id)); };
    for (;;) {
        const GridResult r = RunGrid(sp, hk, cells, g_changeState, current);
        if (r.kind == GridResult::Cancel) return false;
        if (get && !master.empty() && !inDb(r.id)) {
            UiMessage("この種類は、ゲームのデータに無いので入手できません。");
            continue;
        }
        if (!master.empty() && !inDb(r.id)
            && !UiMessage("このIDは実行中のマスタDBにありません。\n書き込むとゲームが落ちることがあります。\n選びますか？", true))
            continue;
        out = r.id;
        return true;
    }
}

int PickOwned(const std::vector<JaraSlot> &owned, u32 startSlotId)
{
    std::vector<GridCell> cells;
    for (size_t i = 0; i < owned.size(); ++i) {
        const TableEntry *e = JE(owned[i].rec.MasterId());
        GridCell g;
        g.id = owned[i].slot + 1;                 // grid id = slot + 1 (unique, never 0)
        g.ref = (int)i;
        g.search = FoldForSearch((e ? e->name + " " + ExtraStr(e, col::JYomi) + " " + TypeOf(e) : std::string("未登録"))
                                 + " lv" + std::to_string(owned[i].rec.Level()) + " #" + std::to_string(owned[i].slot + 1));
        cells.push_back(g);
    }
    GridSpec sp;
    sp.header = pal::HeadBlue;
    sp.cursor = { 70, 140, 235 };
    sp.title = "所持ジャラ：編集するジャラを選ぶ";
    sp.unit = "本";
    sp.oy = 30;
    sp.leftArrow = { 6, 80, 13, 39 };
    sp.rightArrow = { 300, 80, 14, 39 };
    sp.scroll = { 22, 169, 275, 7 };
    sp.note = "#は所持枠の番号";
    sp.sorts = { "番号順", "図鑑順", "ブランド順", "レア順", "レベル順", "名前順" };
    sp.third = "B閉じる";
    GridHooks hk;
    hk.drawCell = [&](Canvas &c, const GridCell &g, int x, int y) {
        const JaraSlot &s = owned[g.ref];
        DrawJaraIcon(c, s.rec.MasterId(), x, y);
        c.Tiny(x + 3, y + 3, "#" + std::to_string(s.slot + 1), { 150, 190, 255 }, { 20, 28, 50 });
        const std::string lv = "Lv" + std::to_string(s.rec.Level());
        c.Tiny(x + 43 - Canvas::TinyWidth(lv), y + 36, lv, { 255, 255, 255 }, { 30, 30, 34 });
    };
    hk.less = [&](const GridCell &a, const GridCell &b, int sort) {
        const JaraSlot &x = owned[a.ref], &y = owned[b.ref];
        switch (sort) {
        case 1: return JaraLess(x.rec.MasterId(), y.rec.MasterId(), 0);
        case 2: return JaraLess(x.rec.MasterId(), y.rec.MasterId(), 1);
        case 3: return JaraLess(x.rec.MasterId(), y.rec.MasterId(), 2);
        case 4: return x.rec.Level() != y.rec.Level() ? x.rec.Level() > y.rec.Level() : x.slot < y.slot;
        case 5: return JaraLess(x.rec.MasterId(), y.rec.MasterId(), 4);
        default: return x.slot < y.slot;
        }
    };
    hk.drawTop = [&](Canvas &top, const GridCell *g, int) {
        if (!g) return;
        const JaraSlot &s = owned[g->ref];
        auto rows = JaraKindRows(s.rec.MasterId());
        rows.resize(3);
        rows.push_back({ "ジャラレベル", std::to_string(s.rec.Level()) + (s.rec.Limit() ? " (限界突破 " + std::to_string(s.rec.Limit()) + ")" : "") });
        rows.push_back({ "ジャラカラー", ColorName(s.rec.ColorId()) });
        rows.push_back({ "所持枠", "#" + std::to_string(s.slot + 1) });
        DrawTopRows(top, rows);
    };
    const GridResult r = RunGrid(sp, hk, cells, g_ownedState, startSlotId);
    return r.kind == GridResult::Picked ? cells[r.index].ref : -1;
}

// ---------------- colour select ----------------

struct ColorChoice { u32 color; u32 level; };

bool ColorSelect(const JaraRecord &rec, const JaraColors &cols, ColorChoice &out)
{
    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    int cursor = std::max(0, cols.StepOf(rec.ColorId()));
    const Rect close{ 288, 8, 21, 19 }, decide{ 238, 211, 71, 21 };
    auto cellR = [](int i) { return Rect{ 15 + (i / 5) * 148, 88 + (i % 5) * 23, 142, 22 }; };
    for (;;) {
        const Input in = Input::Poll();
        const int before = cursor;
        bool confirm = false;
        if (in.pressed & Key::B) return false;
        if (in.pressed & Key::A) confirm = true;
        if ((in.pressed & Key::DPadUp) && cursor % 5 > 0) --cursor;
        if ((in.pressed & Key::DPadDown) && cursor % 5 < 4 && cursor + 1 < (int)cols.count) ++cursor;
        if ((in.pressed & Key::DPadLeft) && cursor >= 5) cursor -= 5;
        if ((in.pressed & Key::DPadRight) && cursor + 5 < (int)cols.count) cursor += 5;
        if (in.tap) {
            if (close.Hit(in.tx, in.ty)) return false;
            if (decide.Hit(in.tx, in.ty)) confirm = true;
            for (int i = 0; i < (int)cols.count; ++i)
                if (cellR(i).Hit(in.tx, in.ty)) { if (i == cursor) confirm = true; cursor = i; }
            rd.Mark();
        }
        if (cursor != before) rd.Mark();
        if (confirm && cols.count) {
            out.color = cols.id[cursor];
            out.level = std::max<u32>(rec.Level(), (u32)cursor + 1);
            return true;
        }
        if (!rd.Need()) { EndFrame(); continue; }

        DrawWindow(bot);
        DrawTitle(bot, "ジャラカラー選択", 140);
        DrawCloseBox(bot, close);
        DrawJaraHeader(bot, rec.MasterId());
        const std::string lv = "ジャラレベル:" + std::to_string(rec.Level());
        bot.Text(62, 60, lv, pal::Text);
        const int nowX = 62 + TextWidth(lv) + 6;
        bot.Text(nowX, 60, "現在:", pal::Text);
        bot.Blit(Assets().parts.Get("tagL" + std::to_string(rec.ColorId())), nowX + TextWidth("現在:") + 4, 58);
        bot.Blit(OrbFor(rec.Limit()), 260, 46);
        DrawGroup(bot, { 10, 84, 300, 123 }, "");
        for (int i = 0; i < (int)cols.count; ++i) {
            const Rect r = cellR(i);
            const bool locked = rec.Level() < (u32)i + 1;
            bot.Fill(r, { 14, 13, 19 });
            bot.Box(r, { 60, 59, 66 });
            bot.Text(r.x + 4, r.y + 3, "Lv" + std::to_string(i + 1), locked ? Rgb{ 96, 96, 100 } : pal::Text);
            bot.Blit(Assets().parts.Get("tagL" + std::to_string(cols.id[i])), r.x + 35, r.y + 2,
                     locked ? Canvas::Mode::Grey : Canvas::Mode::Normal);
            if (locked) bot.Text(r.x + 106, r.y + 3, "未解放", { 110, 110, 114 });
            else if (cols.id[i] == rec.ColorId()) bot.Disc(r.x + 113, r.y + 11, 4, pal::Green);
        }
        if (cols.count) {
            DrawFocus(bot, cellR(cursor));
            const u32 need = (u32)cursor + 1;
            std::string msg;
            if (rec.Level() < need)
                msg = "Lv" + std::to_string(need) + " で解放 → 決定でレベルを " + std::to_string(need) + " に上げます";
            else if (cols.id[cursor] == rec.ColorId()) msg = "いまの色です";
            else msg = "決定で " + std::string(ColorName(cols.id[cursor])) + " にします";
            bot.Text(15, 214, FitText(msg, 218), { 232, 160, 30 });
        } else {
            bot.Text(15, 214, "色データを読めません (マスタDB)", { 232, 160, 30 });
        }
        DrawButton(bot, decide, "決定");
        bot.Present(OSD::GetBottomScreen());
        top.Clear(pal::Black);
        DrawTopRows(top, JaraTopRows(rec, cols));
        top.Present(OSD::GetTopScreen());
        rd.Done();
        EndFrame();
    }
}

// ---------------- edit screen ----------------

enum Focus { FChange, FColor, FMinus, FPlus, FWaza, FBreak, FOm1, FOm2, FRevert, FSave, FClose, FCount };

void EditJara(JaraAccess &acc, JaraSlot s)
{
    EditorAssets &A = Assets();
    JaraRecord saved = s.rec;                      // what is in RAM now (opened / last saved)
    const JaraRecord opened = s.rec;
    JaraColors cols;
    acc.ReadColors(s.rec.MasterId(), cols);
    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    int focus = FChange;
    std::vector<Rect> R(FCount);
    R[FChange] = { 12, 80, 109, 21 };  R[FColor] = { 125, 80, 185, 21 };
    R[FMinus] = { 185, 57, 23, 18 };   R[FPlus] = { 213, 57, 23, 18 };
    for (int i = 0; i < 4; ++i) R[FWaza + i] = { 113, 120 + 21 * i, 189, 20 };
    R[FRevert] = { 12, 211, 145, 21 }; R[FSave] = { 163, 211, 147, 21 };
    R[FClose] = { 288, 8, 21, 19 };
    auto dirty = [&]() { return s.rec.raw != saved.raw; };
    auto setLevel = [&](u32 lv) {
        lv = std::max<u32>(1, std::min<u32>(lv, 10));
        s.rec.SetLevel(lv);
        const u32 need = LimitNeededFor(lv);
        if (s.rec.Limit() < need) s.rec.SetLimit(need);       // raise only, as in the game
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
        if (in.pressed & Key::L) act = FMinus;
        if (in.pressed & Key::R) act = FPlus;
        if (in.tap) for (int i = 0; i < FCount; ++i) if (R[i].Hit(in.tx, in.ty)) { act = i; focus = i; }
        if (focus != before) rd.Mark();

        u32 v = 0;
        switch (act) {
        case FChange:
            if (PickJaraKind(acc, s.rec.MasterId(), v) && v != s.rec.MasterId()) {
                s.rec.Set32(jara::MasterId, v);
                acc.ReadColors(v, cols);
                // a colour the new kind does not have would be reset by the game on load (0x51EA70): use step 0
                if (cols.count && cols.StepOf(s.rec.ColorId()) < 0) s.rec.SetColorId(cols.id[0]);
            }
            break;
        case FColor: {
            ColorChoice ch;
            if (ColorSelect(s.rec, cols, ch)) { setLevel(ch.level); s.rec.SetColorId(ch.color); }
            break;
        }
        case FMinus: setLevel(s.rec.Level() - 1); break;
        case FPlus:  setLevel(s.rec.Level() + 1); break;
        case FWaza:
            if (PickWaza("ジャラワザ", A.t.waza, A.t.jbreak, s.rec.Get32(map::Waza), v)) s.rec.Set32(map::Waza, v);
            break;
        case FBreak:
            if (PickWaza("ジャラブレイク", A.t.waza, A.t.jbreak, s.rec.Get32(map::JaraBreak), v)) s.rec.Set32(map::JaraBreak, v);
            break;
        case FOm1:
            if (PickSkill("おまけパワー1", { { "おまけ", &A.t.omake } }, s.rec.Get32(map::Omake1), v)) s.rec.Set32(map::Omake1, v);
            break;
        case FOm2:
            if (PickSkill("おまけパワー2", { { "おまけ", &A.t.omake } }, s.rec.Get32(map::Omake2), v)) s.rec.Set32(map::Omake2, v);
            break;
        case FRevert:
            s.rec = opened;
            acc.ReadColors(s.rec.MasterId(), cols);
            break;
        case FSave: {
            MasterRec m;
            if (!acc.FindMaster(s.rec.MasterId(), m)) { UiMessage("このジャラIDはマスタDBに無いので保存しません"); break; }
            if (!acc.Refresh() || !acc.Write(s, saved)) { UiMessage("書き込み失敗\n(所持枠が変わった可能性があります)"); return; }
            saved = s.rec;
            UiMessage("保存しました");
            break;
        }
        case FClose:
            if (dirty() && !UiMessage("保存していない変更があります。\n破棄して閉じますか？", true)) break;
            return;
        default: break;
        }
        if (act >= 0) rd.Mark();
        if (!rd.Need()) { EndFrame(); continue; }

        // ---------- bottom ----------
        const JaraRecord &r = s.rec;
        DrawWindow(bot);
        DrawTitle(bot, "ジャラ編集", 120);
        if (dirty()) bot.Text(218, 9, "*未保存", pal::Unsaved);
        DrawCloseBox(bot, R[FClose]);
        DrawJaraHeader(bot, r.MasterId());
        bot.Text(62, 60, "ジャラレベル:", pal::Text);
        const Rect lvf{ 141, 57, 39, 18 };
        bot.Fill(lvf, pal::FieldGrey);
        bot.Box(lvf, { 150, 150, 150 });
        bot.Text(146, 58, std::to_string(r.Level()), { 90, 90, 92 });
        DrawButton(bot, R[FMinus], "－", r.Level() > 1);
        DrawButton(bot, R[FPlus], "＋", r.Level() < 10);
        bot.Blit(OrbFor(r.Limit()), 241, 46);
        DrawButton(bot, R[FChange], "ジャラ変更");
        DrawButton(bot, R[FColor], "");
        bot.Text(R[FColor].x + 9, R[FColor].y + 2, "カラー", pal::TextDark);
        bot.Blit(A.parts.Get("tagL" + std::to_string(r.ColorId())), R[FColor].R() - 76, R[FColor].y + 2);
        DrawGroup(bot, { 10, 112, 300, 95 }, "ワザ・パワー");
        const char *labels[4] = { "ジャラワザ:", "ジャラブレイク:", "おまけパワー1:", "おまけパワー2:" };
        const u32 ids[4] = { r.Get32(map::Waza), r.Get32(map::JaraBreak), r.Get32(map::Omake1), r.Get32(map::Omake2) };
        for (int i = 0; i < 4; ++i) {
            const Rect f = R[FWaza + i];
            bot.Text(17, f.y + 2, labels[i], pal::Text);
            DrawField(bot, f);
            int tx = f.x + 8;
            if (i < 2) { DrawTechIcon(bot, f.x + 1, f.y, ids[i], i == 1); tx = f.x + 24; }
            const std::string name = i == 0 ? SkillName(ids[i], A.t.waza, A.t.jbreak)
                                   : i == 1 ? SkillName(ids[i], A.t.jbreak, A.t.waza)
                                            : SkillName(ids[i], A.t.omake, A.t.omake);
            bot.Text(tx, f.y + 2, FitText(name, f.R() - tx - 4), pal::TextDark);
        }
        DrawButton(bot, R[FRevert], "元に戻す");
        DrawButton(bot, R[FSave], "保存");
        DrawFocus(bot, R[focus]);
        bot.Present(OSD::GetBottomScreen());
        top.Clear(pal::Black);
        DrawTopRows(top, JaraTopRows(r, cols));
        top.Present(OSD::GetTopScreen());
        rd.Done();
        EndFrame();
    }
}

} // namespace


bool OpenJaraEditorAt(const CursorTarget &ct)
{
    if (ct.Category() != inv::CatJara) return false;
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return true;   // handled: message shown
    const EditorOpen open;
    A.Load();
    JaraAccess acc;
    JaraSlot js;
    g_openWhy.clear();
    if (!acc.Refresh()) { g_openWhy = "jara: inventory not found"; return false; }
    if (!acc.Read(ct.Slot(), js)) { g_openWhy = Utils::Format("jara: slot %lu ", (unsigned long)ct.Slot()) + acc.Peek(ct.Slot()); return false; }
    // list entries carry the same handle; the serial (bits 17-31) is only reported, slot + category already matched in Read
    if ((js.rec.Get32(jara::Handle) & 0xFFFF) != (ct.handle & 0xFFFF)) {
        g_openWhy = Utils::Format("jara: handle %08lX != %08lX", (unsigned long)js.rec.Get32(jara::Handle), (unsigned long)ct.handle);
        return false;
    }
    if (!A.t.jara.Loaded()) LoadingDone(), MessageBox("表データが読めません: " + std::string(kDataDir) + "\n" + A.MissingList())();
    EditJara(acc, js);
    ReleaseEditorMemory();
    return true;
}

void OpenJaraEditorFromList()
{
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return;
    const EditorOpen open;
    A.Load();
    JaraAccess acc;
    std::vector<JaraSlot> owned;
    if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) {
        LoadingDone();
        MessageBox("所持ジャラが読めません")();
        return;
    }
    u32 last = 0;
    for (;;) {
        const int i = PickOwned(owned, last);
        if (i < 0) break;
        last = owned[i].slot + 1;
        EditJara(acc, owned[i]);
        owned.clear();
        if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) break;   // re-read: the edit may have changed it
    }
    ReleaseEditorMemory();
}

void BulkJara(JaraBulk what)
{
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return;
    const EditorOpen open;
    A.Load();
    JaraAccess acc;
    std::vector<JaraSlot> all, owned;
    if (!acc.Refresh() || !acc.ListOwned(all)) { LoadingDone(); MessageBox("所持ジャラが読めません")(); ReleaseEditorMemory(); return; }
    for (const JaraSlot &js : all) {                      // 武器だけ（ドリンク・コロンを武器に変えたりしない）
        MasterRec m;
        if (acc.FindMaster(js.rec.MasterId(), m) && m.type == db::Weapon.type) owned.push_back(js);
    }
    std::vector<JaraSlot>().swap(all);
    if (owned.empty()) { LoadingDone(); MessageBox("所持ジャラ（武器）がありません")(); ReleaseEditorMemory(); return; }

    static const char *kWhat[] = { "ジャラ", "ジャラレベル", "ジャラワザ", "ジャラブレイク", "おまけパワー1", "おまけパワー2" };
    if (what != JaraBulk::Kind) LoadingDone();               // 絵の一覧でなく、キーボードが出る
    u32 v = 0;
    bool ok = false;
    std::string label;
    switch (what) {
    case JaraBulk::Kind: {
        ok = PickJaraKind(acc, 0, v);
        MasterRec m;
        if (ok && (!acc.FindMaster(v, m) || m.type != db::Weapon.type)) {
            UiMessage("武器のジャラ（マスタDBにあるもの）を選んでください");
            ok = false;
        }
        if (ok) label = JaraDisplayName(A.t.jara.Find(v));
        break;
    }
    case JaraBulk::Level: {
        Keyboard kb("全ジャラのジャラレベル (1〜10)\n限界突破が足りないジャラは、ゲームと同じく必要な段階まで上げます");
        kb.IsHexadecimal(false);
        ok = kb.Open(v, 10) >= 0 && v >= 1 && v <= 10;
        label = "Lv" + std::to_string(v);
        break;
    }
    case JaraBulk::Waza:
        ok = PickWaza("全ジャラのジャラワザ", A.t.waza, A.t.jbreak, 0, v);
        label = SkillName(v, A.t.waza, A.t.jbreak);
        break;
    case JaraBulk::Break:
        ok = PickWaza("全ジャラのジャラブレイク", A.t.waza, A.t.jbreak, 0, v);
        label = SkillName(v, A.t.jbreak, A.t.waza);
        break;
    case JaraBulk::Omake1:
    case JaraBulk::Omake2:
        ok = PickSkill(what == JaraBulk::Omake1 ? "全ジャラのおまけパワー1" : "全ジャラのおまけパワー2", { { "おまけ", &A.t.omake } }, 0, v);
        label = SkillName(v, A.t.omake, A.t.omake);
        break;
    }
    const std::string item = kWhat[(int)what];
    if (ok) ok = UiMessage("所持ジャラ " + std::to_string(owned.size()) + " 本の\n" + item + " を\n" + label + "\nにします。よろしいですか？", true);
    u32 done = 0, failed = 0;
    if (ok) {
        JaraColors cols;
        if (what == JaraBulk::Kind) acc.ReadColors(v, cols);
        acc.Refresh();
        for (const JaraSlot &js : owned) {
            JaraSlot n = js;
            switch (what) {
            case JaraBulk::Kind:
                n.rec.Set32(jara::MasterId, v);
                // 新しい種類に無い色はゲームがロード時に戻す（0x51EA70）ので、1 段目の色にする（エディターと同じ）
                if (cols.count && cols.StepOf(n.rec.ColorId()) < 0) n.rec.SetColorId(cols.id[0]);
                break;
            case JaraBulk::Level:
                n.rec.SetLevel(v);
                if (n.rec.Limit() < LimitNeededFor(v)) n.rec.SetLimit(LimitNeededFor(v));
                break;
            case JaraBulk::Waza:   n.rec.Set32(map::Waza, v); break;
            case JaraBulk::Break:  n.rec.Set32(map::JaraBreak, v); break;
            case JaraBulk::Omake1: n.rec.Set32(map::Omake1, v); break;
            case JaraBulk::Omake2: n.rec.Set32(map::Omake2, v); break;
            }
            if (n.rec.raw == js.rec.raw) { ++done; continue; }
            if (acc.Write(n, js.rec)) ++done; else ++failed;
        }
    }
    ReleaseEditorMemory();
    if (ok)
        MessageBox(item + " 一括変更: " + std::to_string(done) + " 本" + (failed ? "（失敗 " + std::to_string(failed) + " 本）" : std::string()))();
}

// ---- お宝ハック（Treasure.cpp）用 ----
bool PickJaraForReward(u32 current, u32 &out, std::string &name, bool get)
{
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return false;
    const EditorOpen open;
    A.Load();
    JaraAccess acc;
    acc.Refresh();                                   // マスタDB（ListMaster）用。読めなくても表からは選べる
    const bool ok = PickJaraKind(acc, current, out, get);
    if (ok) name = A.t.jara.Find(out) ? JaraDisplayName(A.t.jara.Find(out)) : Hex8(out);
    ReleaseEditorMemory();
    return ok;
}

// ジャラ（カテゴリ 2）はジャラの読み方で、それ以外（アイテム一覧のアイテム・素材など、カテゴリ 0 / 1 …）は所持品のプールから。
// カテゴリ n の記述子 = 入れ物 [[0x804CD0]+0x10] + 4 + n*0x2C（+4 プール、+0x14 枠の数、+0x16 1 件の大きさ）。
// 1 件の +4 がハンドル、+8 がマスターID（作成 0x7542A0 / 0x75E8F0 / 0x75455C: 記録 = 1 件 +4、[記録] = ハンドル、[記録+4] = ID）
static bool PoolItemId(const CursorTarget &ct, u32 &out)
{
    u32 g = 0, box = 0, pool = 0;
    u16 cap = 0, stride = 0;
    const u32 cat = ct.Category();
    if (cat >= 0x17) return false;
    if (!Process::Read32(snack::Global, g) || !IsHeapPtr(g) || !Process::Read32(g + 0x10, box) || !IsHeapPtr(box)) return false;
    const u32 d = box + inv::CatBase + cat * inv::CatStride;
    if (!Process::Read32(d + inv::PoolPtr, pool) || !IsHeapPtr(pool)) return false;
    if (!Process::Read16(d + inv::Capacity, cap) || !Process::Read16(d + inv::ElemStride, stride) || stride < 0xC) return false;
    if (ct.Slot() >= cap) return false;
    const u32 obj = pool + ct.Slot() * stride;
    u32 h = 0, id = 0;
    if (!Process::Read32(obj + 4, h) || (h & 0xFFFF) != (ct.handle & 0xFFFF)) return false;
    if (!Process::Read32(obj + 8, id) || id == 0) return false;
    out = id;
    return true;
}

// items.csv を 1 KB ずつ読んで、行頭が "XXXXXXXX," の行の 3 列目（名前）を返す。エディターの表や画像は読まない（メモリをほとんど使わない）
static std::string ItemNameFromCsv(u32 id)
{
    File f;
    if (File::Open(f, std::string(kDataDir) + "items.csv", File::READ) != 0) return std::string();
    const std::string key = Hex8(id) + ",";
    std::string line, found;
    char buf[1024];
    bool done = false;
    const u64 size = f.GetSize();
    u64 pos = 0;
    while (!done && pos < size) {
        const u64 left = size - pos;
        const u32 n = (u32)(left < sizeof(buf) ? left : sizeof(buf));
        pos += n;
        if (f.Read(buf, n) != 0) break;
        for (u32 i = 0; i < n && !done; ++i) {
            if (buf[i] != '\n') { if (line.size() < 512) line += buf[i]; continue; }
            if (line.compare(0, key.size(), key) == 0) {
                // id,category,name,... → 3 列目
                const size_t c1 = line.find(',');
                const size_t c2 = c1 == std::string::npos ? c1 : line.find(',', c1 + 1);
                const size_t c3 = c2 == std::string::npos ? c2 : line.find(',', c2 + 1);
                if (c2 != std::string::npos) found = line.substr(c2 + 1, (c3 == std::string::npos ? line.size() : c3) - c2 - 1);
                done = true;
            }
            line.clear();
        }
    }
    f.Close();
    while (!found.empty() && (found.back() == '\r' || found.back() == ' ')) found.pop_back();
    return found;
}

// items.csv（全種類）→ 種類 + ID の順で名前を決める
static std::string ItemDisplayName(u32 id, u8 type)
{
    const std::string name = ItemNameFromCsv(id);
    if (!name.empty()) return name;
    const char *k = nullptr;
    switch (type) {   // マスター +0xC（item_config の values[4]）
    case 0x0A: k = "ジャラ"; break;
    case 0x14: k = "ヘルメット"; break;
    case 0x1E: k = "アーマー"; break;
    case 0x28: k = "アクセ"; break;
    case 0x32: k = "ドリンク"; break;
    case 0x3C: k = "消費"; break;
    case 0x46: k = "素材"; break;
    default: break;
    }
    return k ? std::string(k) + " " + Hex8(id) : Hex8(id);
}

bool CursorJaraId(u32 &out, std::string &name, u8 *type)
{
    if (type) *type = 0;
    if (!CursorHooksInstalled()) InstallCursorHooks();
    // アイテムリスト: カーソルの要素 → マスター → ID（カテゴリを問わない。ネイティブ 0x47D1F4 と同じ読み方）
    {
        u32 id = 0;
        u8 t = 0;
        if (ItemListIsLatest() && ReadItemListMaster(id, t)) {
            out = id;
            if (type) *type = t;
            name = ItemDisplayName(id, t);
            return true;
        }
    }
    const std::vector<CursorTarget> targets = ReadCursorTargets();
    for (const CursorTarget &ct : targets) {
        u32 hid = 0;
        if (ItemIdFromHandle(ct.handle, hid)) {   // 所持品の 1 件 +8（ジャラも同じ。エディターのメモリは要らない）
            out = hid;
            name = ItemDisplayName(hid, 0);
            return true;
        }
        if (ct.Category() == inv::CatJara) {
            if (!EnsureEditorMemory()) return false;
            EditorAssets &A = Assets();
            A.Load();
            JaraAccess acc;
            JaraSlot js;
            bool ok = acc.Refresh() && acc.Read(ct.Slot(), js) && (js.rec.Get32(jara::Handle) & 0xFFFF) == (ct.handle & 0xFFFF);
            if (ok) {
                out = js.rec.MasterId();
                name = A.t.jara.Find(out) ? JaraDisplayName(A.t.jara.Find(out)) : Hex8(out);
            }
            ReleaseEditorMemory();
            if (ok) return true;
            continue;
        }
        u32 id = 0;
        if (!PoolItemId(ct, id)) continue;
        out = id;
        name = ItemDisplayName(id, 0);
        return true;
    }
    return false;
}

} // namespace sw
