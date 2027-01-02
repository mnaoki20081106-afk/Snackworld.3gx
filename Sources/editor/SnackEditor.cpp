// C++ / SnackEditor.cpp / CTRPF 3gx / Snack World Update build — snack edit / snack change grid
#include "SnackEditor.hpp"
#include "EditorCommon.hpp"
#include "GridPicker.hpp"
#include "JaraData.hpp"
#include "JaraSearch.hpp"
#include "SnackData.hpp"
#include "SwGame.hpp"
#include "SwHook.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace CTRPluginFramework;

namespace sw {

namespace {

GridState g_changeState{ 0, 1, "" };   // starts on the モンスター tab
GridState g_ownedState;

const TableEntry *SE(u32 id) { return Assets().t.snack.Find(id); }
std::string SnackName(u32 id) { const TableEntry *e = SE(id); return e ? e->name : "未登録 " + Hex8(id); }
int Kind(const TableEntry *e) { return ExtraInt(e, col::SKind, 2); }              // 1 人物, 2 モンスター
bool IsBoss(const TableEntry *e) { return e && e->category == "ボス"; }
// 図鑑の区分: 人物 0 / モンスター 1 / ボス 2 / 図鑑外 3。番号（snap）はこの区分ごとに 1 から振られている
int Group(const TableEntry *e)
{
    if (!e) return 3;
    if (e->category == "人物") return 0;
    if (e->category == "モンスター") return 1;
    if (e->category == "ボス") return 2;
    return 3;
}

void DrawFace(Canvas &c, u32 id, int x, int y)
{
    const Sprite *s = Assets().faces.Get(Hex8(id));
    if (s) c.Blit(s, x, y);
    else { c.Fill({ x, y, 32, 32 }, { 60, 60, 70 }); c.TextC({ x, y, 32, 32 }, "?", pal::Text); }
}

std::string HeartsText(u32 pt)
{
    const u32 halves = pt / snack::PointsPerHalfHeart;
    return std::to_string(halves / 2) + (halves & 1 ? ".5" : "");
}

std::vector<std::pair<std::string, std::string>> SnackKindRows(u32 id)
{
    const TableEntry *e = SE(id);
    const int no = ExtraInt(e, col::SSnap);
    return {
        { "スナック", SnackName(id) },
        { "種類", e ? e->category : "-" },
        { "図鑑No.", no ? std::to_string(no) : "図鑑外" },
        { "種族", e ? TribeName(ExtraInt(e, col::STribe)) : "-" },
        { "レア", e ? std::string(SnackRareName(ExtraInt(e, col::SRare))) : "-" },
        { "ID", Hex8(id) + (e && e->flags.find("DLC") != std::string::npos ? "  [DLC]" : "") },
    };
}

bool SnackLess(u32 a, u32 b, int sort)
{
    const TableEntry *x = SE(a), *y = SE(b);
    const int na = ExtraInt(x, col::SSnap), nb = ExtraInt(y, col::SSnap);
    const int ga = Group(x), gb = Group(y);
    // 番号は区分ごと: 人物 → モンスター → ボス → 図鑑外 の順に、区分の中で番号順
    auto byNo = [&]() { return ga != gb ? ga < gb : na != nb ? na < nb : a < b; };
    switch (sort) {
    case 1: { const int p = ExtraInt(x, col::STribe), q = ExtraInt(y, col::STribe); return p != q ? p < q : byNo(); }
    case 2: {   // ボス above 最上位, then 最上位 > 金 > 銀
        const int p = IsBoss(x) ? 3 : ExtraInt(x, col::SRare), q = IsBoss(y) ? 3 : ExtraInt(y, col::SRare);
        return p != q ? p > q : byNo();
    }
    case 3: {
        const std::string p = FoldYomi(ExtraStr(x, col::SYomi)), q = FoldYomi(ExtraStr(y, col::SYomi));
        return p != q ? p < q : byNo();
    }
    default: return byNo();
    }
}

GridSpec SnackGridSpec()
{
    GridSpec sp;
    sp.cols = 8; sp.rows = 4;
    sp.ox = 22; sp.oy = 47; sp.pitchX = 35; sp.pitchY = 35; sp.cellW = 34; sp.cellH = 34;
    sp.leftArrow = { 6, 93, 13, 47 };
    sp.rightArrow = { 303, 93, 11, 47 };
    sp.scroll = { 22, 188, 275, 7 };
    sp.sorts = { "番号順", "種族順", "レア順", "名前順" };
    return sp;
}

// get = true: 「スナック入手」用（題名と、表に無い ID の扱いだけ違う）。model = true: 「主人公モデル変更」用の題名
bool PickSnackKind(u32 current, u32 &out, bool get = false, bool model = false)
{
    std::vector<GridCell> cells;
    for (const TableEntry &e : Assets().t.snack.All()) {
        GridCell g;
        g.id = e.id;
        g.search = FoldForSearch(e.name + " " + ExtraStr(&e, col::SYomi) + " " + e.category + " "
                                 + TribeName(ExtraInt(&e, col::STribe)) + " " + Hex8(e.id));
        g.tail = e.category == "図鑑外" || ExtraInt(&e, col::SSnap) == 0;
        cells.push_back(g);
    }
    GridSpec sp = SnackGridSpec();
    sp.title = model ? "主人公モデル変更：モデルを選ぶ" : get ? "スナック入手：入手するキャラを選ぶ" : "スナック変更：変更先のキャラを選ぶ";
    sp.unit = "体";
    sp.subBar = true;
    sp.fromName = get ? std::string(model ? "主人公" : "入手") : SnackName(current);
    sp.tabs = { "人物", "モンスター", "ボス" };
    if (SE(current)) g_changeState.tab = IsBoss(SE(current)) ? 2 : Kind(SE(current)) == 1 ? 0 : 1;
    GridHooks hk;
    hk.drawCell = [](Canvas &c, const GridCell &g, int x, int y) { DrawFace(c, g.id, x + 1, y + 1); };
    hk.less = [](const GridCell &a, const GridCell &b, int s) { return SnackLess(a.id, b.id, s); };
    hk.inTab = [](const GridCell &g, int tab) {
        const TableEntry *e = SE(g.id);
        if (tab == 2) return IsBoss(e);
        return !IsBoss(e) && Kind(e) == (tab == 0 ? 1 : 2);
    };
    hk.name = [](const GridCell &g) { return SnackName(g.id); };
    hk.drawTop = [](Canvas &top, const GridCell *g, int) { if (g) DrawTopRows(top, SnackKindRows(g->id)); };
    const GridResult r = RunGrid(sp, hk, cells, g_changeState, current);
    if (r.kind == GridResult::Cancel) return false;
    if (!get && r.kind == GridResult::IdInput && !SE(r.id)
        && !UiMessage("snack.csv に無いIDです。\n存在しないIDはゲームが落ちることがあります。\n書きますか？", true))
        return false;
    out = r.id;
    return true;
}

GridState g_charaWazaState{ 0, 1, "" };   // starts on the モンスター tab

bool PickCharaGridImpl(const std::string &title, u32 &param)
{
    std::vector<GridCell> cells;
    for (const TableEntry &e : Assets().t.snack.All()) {
        if (!Assets().t.charaWaza.Find(e.id)) continue;            // ワザの分からないキャラは出さない
        GridCell g;
        g.id = e.id;
        g.search = FoldForSearch(e.name + " " + ExtraStr(&e, col::SYomi) + " " + e.category + " "
                                 + TribeName(ExtraInt(&e, col::STribe)) + " " + Hex8(e.id));
        g.tail = e.category == "図鑑外" || ExtraInt(&e, col::SSnap) == 0;
        cells.push_back(g);
    }
    GridSpec sp = SnackGridSpec();
    sp.title = title;
    sp.unit = "体";
    sp.subBar = true;
    sp.tabs = { "人物", "モンスター", "ボス" };
    GridHooks hk;
    hk.drawCell = [](Canvas &c, const GridCell &g, int x, int y) { DrawFace(c, g.id, x + 1, y + 1); };
    hk.less = [](const GridCell &a, const GridCell &b, int s) { return SnackLess(a.id, b.id, s); };
    hk.inTab = [](const GridCell &g, int tab) {
        const TableEntry *e = SE(g.id);
        if (tab == 2) return IsBoss(e);
        return !IsBoss(e) && Kind(e) == (tab == 0 ? 1 : 2);
    };
    hk.name = [](const GridCell &g) { return SnackName(g.id); };
    hk.drawTop = [](Canvas &top, const GridCell *g, int) { if (g) DrawTopRows(top, SnackKindRows(g->id)); };
    const GridResult r = RunGrid(sp, hk, cells, g_charaWazaState, param);
    if (r.kind != GridResult::Picked) return false;
    param = r.id;
    return true;
}

int PickOwnedSnack(const std::vector<SnackSlot> &owned, u32 startId)
{
    std::vector<GridCell> cells;
    for (size_t i = 0; i < owned.size(); ++i) {
        const TableEntry *e = SE(owned[i].rec.ParamId());
        GridCell g;
        g.id = owned[i].slot + 1;
        g.ref = (int)i;
        g.search = FoldForSearch((e ? e->name + " " + ExtraStr(e, col::SYomi) + " " + e->category : std::string("未登録"))
                                 + " #" + std::to_string(owned[i].slot + 1));
        cells.push_back(g);
    }
    GridSpec sp = SnackGridSpec();
    sp.header = pal::HeadBlue;
    sp.cursor = { 70, 140, 235 };
    sp.title = "所持スナック：編集するスナックを選ぶ";
    sp.unit = "体";
    sp.oy = 30;
    sp.leftArrow = { 6, 76, 13, 47 };
    sp.rightArrow = { 303, 76, 11, 47 };
    sp.scroll = { 22, 172, 275, 7 };
    sp.note = "#は所持枠の番号";
    sp.sorts = { "番号順", "図鑑順", "種族順", "レア順", "名前順" };
    sp.third = "B閉じる";
    GridHooks hk;
    hk.drawCell = [&](Canvas &c, const GridCell &g, int x, int y) {
        DrawFace(c, owned[g.ref].rec.ParamId(), x + 1, y + 1);
        c.Tiny(x + 2, y + 2, "#" + std::to_string(owned[g.ref].slot + 1), { 150, 190, 255 }, { 20, 28, 50 });
    };
    hk.less = [&](const GridCell &a, const GridCell &b, int s) {
        const SnackSlot &x = owned[a.ref], &y = owned[b.ref];
        if (s == 0) return x.slot < y.slot;
        return SnackLess(x.rec.ParamId(), y.rec.ParamId(), s - 1);
    };
    hk.drawTop = [&](Canvas &top, const GridCell *g, int) {
        if (!g) return;
        const SnackSlot &s = owned[g->ref];
        auto rows = SnackKindRows(s.rec.ParamId());
        rows.resize(4);
        rows.push_back({ "キズナ", "♡" + HeartsText(s.rec.Kizuna()) + " / " + std::to_string(KizunaCapFor(s.rec.Limit()) / 40) });
        rows.push_back({ "所持枠", "#" + std::to_string(s.slot + 1) });
        DrawTopRows(top, rows);
    };
    const GridResult r = RunGrid(sp, hk, cells, g_ownedState, startId);
    return r.kind == GridResult::Picked ? cells[r.index].ref : -1;
}

const char *LimitName(u32 st)
{
    static const char *k[] = { "なし", "ドラゴンハートビーンズ", "ドラゴンハートビーンズG" };
    return k[st > 2 ? 2 : st];
}

enum Focus { FChange, FMinus, FPlus, FLimit, FRevert, FSave, FClose, FCount };

void EditSnack(SnackAccess &acc, SnackSlot s)
{
    EditorAssets &A = Assets();
    SnackRecord saved = s.rec;
    const SnackRecord opened = s.rec;
    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    int focus = FChange;
    std::vector<Rect> R(FCount);
    R[FChange] = { 111, 73, 197, 20 };
    R[FMinus] = { 206, 126, 23, 20 };  R[FPlus] = { 234, 126, 23, 20 };
    R[FLimit] = { 83, 158, 218, 20 };
    R[FRevert] = { 12, 211, 145, 21 }; R[FSave] = { 163, 211, 147, 21 };
    R[FClose] = { 288, 8, 21, 19 };
    const int heartX = 14, heartY = 128, heartPitch = 22;
    auto dirty = [&]() { return s.rec.raw != saved.raw; };
    auto setPt = [&](int pt) {
        const int cap = (int)KizunaCapFor(s.rec.Limit());
        s.rec.SetKizuna((u32)std::max(0, std::min(pt, cap)));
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
        if (in.tap) {
            for (int i = 0; i < FCount; ++i) if (R[i].Hit(in.tx, in.ty)) { act = i; focus = i; }
            // tapping a heart sets the value: left half = ♡k+0.5, right half = ♡k+1
            for (int k = 0; k < 7; ++k) {
                const Rect h{ heartX + k * heartPitch, heartY - 2, 20, 20 };
                if (h.Hit(in.tx, in.ty)) { setPt((2 * k + (in.tx - h.x < 10 ? 1 : 2)) * (int)snack::PointsPerHalfHeart); rd.Mark(); }
            }
        }
        if (focus != before) rd.Mark();

        u32 v = 0;
        switch (act) {
        case FChange:
            if (PickSnackKind(s.rec.ParamId(), v)) s.rec.Set32(snack::ParamId, v);
            break;
        case FMinus: setPt((int)s.rec.Kizuna() - 2 * (int)snack::PointsPerHalfHeart); break;
        case FPlus:  setPt((int)s.rec.Kizuna() + 2 * (int)snack::PointsPerHalfHeart); break;
        case FLimit: {
            std::vector<std::string> opts;
            for (u32 st = 0; st < 3; ++st) opts.push_back(std::string(LimitName(st)) + "  (♡" + std::to_string(KizunaCapFor(st) / 40) + "まで)");
            Keyboard k("限界突破\n現在: " + std::string(LimitName(s.rec.Limit())), opts);
            const int i = k.Open();
            if (i >= 0) { s.rec.SetLimit((u32)i); setPt((int)s.rec.Kizuna()); }
            break;
        }
        case FRevert: s.rec = opened; break;
        case FSave:
            if (!SE(s.rec.ParamId()) && !UiMessage("snack.csv に無いIDです。保存しますか？", true)) break;
            if (!acc.Refresh() || !acc.Write(s)) { UiMessage("書き込み失敗\n(所持枠が変わった可能性があります)"); return; }
            saved = s.rec;
            UiMessage("保存しました");
            break;
        case FClose:
            if (dirty() && !UiMessage("保存していない変更があります。\n破棄して閉じますか？", true)) break;
            return;
        default: break;
        }
        if (act >= 0) rd.Mark();
        if (!rd.Need()) { EndFrame(); continue; }

        // ---------- bottom ----------
        const SnackRecord &r = s.rec;
        const TableEntry *e = SE(r.ParamId());
        DrawWindow(bot);
        DrawTitle(bot, "スナック編集", 128);
        if (dirty()) bot.Text(218, 9, "*未保存", pal::Unsaved);
        DrawCloseBox(bot, R[FClose]);
        if (const Sprite *card = A.cards.Get(Hex8(r.ParamId()))) bot.Blit(card, 12, 33);
        else { bot.Fill({ 12, 33, 92, 64 }, { 40, 40, 48 }); bot.TextC({ 12, 33, 92, 64 }, "?", pal::Text); }
        bot.Text(111, 36, FitText(SnackName(r.ParamId()), 196), pal::Text);
        const int no = ExtraInt(e, col::SSnap);
        bot.Text(111, 53, (e ? e->category : std::string("-")) + "  " + (no ? "No." + std::to_string(no) : std::string("図鑑外")), pal::TextDim);
        DrawButton(bot, R[FChange], "スナック変更");
        DrawGroup(bot, { 10, 113, 300, 76 }, "キズナ");
        const u32 cap = KizunaCapFor(r.Limit());
        const u32 halves = r.Kizuna() / snack::PointsPerHalfHeart;
        const Sprite *full = A.parts.Get("heart"), *shape = A.parts.Get("heart0");
        for (u32 k = 0; k < 7; ++k) {
            const int x = heartX + (int)k * heartPitch, y = heartY;
            const bool open = (k + 1) * 40 <= cap;
            if (!open) bot.Blit(shape, x + 2, y + 2, Canvas::Mode::Outline, { 80, 18, 28 });
            else if (halves >= 2 * (k + 1)) bot.Blit(full, x, y);
            else {
                bot.Blit(shape, x + 2, y + 2, Canvas::Mode::Tint, { 48, 30, 22 });
                if (halves == 2 * k + 1) bot.Blit(full, x, y, Canvas::Mode::Normal, {}, nullptr, 0, 0, 10, 16);
            }
        }
        if (r.Limit() == 1) bot.Blit(A.parts.Get("bean"), 171, 121);
        if (r.Limit() >= 2) bot.Blit(A.parts.Get("beanG"), 171, 121);
        DrawButton(bot, R[FMinus], "－", r.Kizuna() > 0);
        DrawButton(bot, R[FPlus], "＋", r.Kizuna() < cap);
        bot.Text(263, 128, HeartsText(r.Kizuna()) + "/" + std::to_string(cap / 40), pal::Text);
        bot.Text(16, 160, "限界突破:", pal::Text);
        DrawButton(bot, R[FLimit], LimitName(r.Limit()));
        DrawButton(bot, R[FRevert], "元に戻す");
        DrawButton(bot, R[FSave], "保存");
        DrawFocus(bot, R[focus]);
        bot.Present(OSD::GetBottomScreen());
        top.Clear(pal::Black);
        auto rows = SnackKindRows(r.ParamId());
        rows.insert(rows.begin() + 5, { "キズナ", "♡" + HeartsText(r.Kizuna()) + " / " + std::to_string(cap / 40)
                                                   + "  (" + std::to_string(r.Kizuna()) + "pt)" });
        rows.insert(rows.begin() + 6, { "限界突破", LimitName(r.Limit()) });
        rows.push_back({ "所持枠", "#" + std::to_string(s.slot + 1) });
        DrawTopRows(top, rows);
        top.Present(OSD::GetTopScreen());
        rd.Done();
        EndFrame();
    }
}

} // namespace

bool PickCharaGrid(const std::string &title, u32 &param) { return PickCharaGridImpl(title, param); }


bool OpenSnackEditorAt(const CursorTarget &ct)
{
    if (ct.Category() != snack::Category) return false;
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return true;   // handled: message shown
    const EditorOpen open;
    A.Load();
    SnackAccess acc;
    SnackSlot ss;
    g_openWhy.clear();
    if (!acc.Refresh()) { g_openWhy = "snack: inventory not found"; return false; }
    if (!acc.Read(ct.Slot(), ss)) { g_openWhy = Utils::Format("snack: slot %lu ", (unsigned long)ct.Slot()) + acc.Peek(ct.Slot()); return false; }
    if ((ss.rec.Get32(snack::Handle) & 0xFFFF) != (ct.handle & 0xFFFF)) {
        g_openWhy = Utils::Format("snack: handle %08lX != %08lX", (unsigned long)ss.rec.Get32(snack::Handle), (unsigned long)ct.handle);
        return false;
    }
    if (!A.t.snack.Loaded()) LoadingDone(), MessageBox("snack.csv が読めません: " + std::string(kDataDir))();
    EditSnack(acc, ss);
    ReleaseEditorMemory();
    return true;
}

void OpenSnackEditorFromList()
{
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return;
    const EditorOpen open;
    A.Load();
    SnackAccess acc;
    std::vector<SnackSlot> owned;
    if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) {
        LoadingDone();
        MessageBox("所持スナックが読めません")();
        return;
    }
    u32 last = 0;
    for (;;) {
        const int i = PickOwnedSnack(owned, last);
        if (i < 0) break;
        last = owned[i].slot + 1;
        EditSnack(acc, owned[i]);
        owned.clear();
        if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) break;
    }
    ReleaseEditorMemory();
}

void BulkSnack(SnackBulk what)
{
    EditorAssets &A = Assets();
    if (!EnsureEditorMemory()) return;
    const EditorOpen open;
    A.Load();
    SnackAccess acc;
    std::vector<SnackSlot> owned;
    if (!acc.Refresh() || !acc.ListOwned(owned) || owned.empty()) { LoadingDone(); MessageBox("所持スナックが読めません")(); ReleaseEditorMemory(); return; }

    u32 v = 0;
    bool ok = false, toCap = false;
    std::string label;
    if (what == SnackBulk::Kind) {
        ok = PickSnackKind(0, v);
        label = SnackName(v);
    } else {
        LoadingDone();
        Keyboard kb("全スナックのきずな", { "それぞれの上限まで (限界突破の段階に合わせる)", "ハートの数を入力" });
        const int r = kb.Open();
        if (r == 0) { ok = true; toCap = true; label = "上限"; }
        else if (r == 1) {
            float hearts = 7.0f;
            Keyboard kh("ハートの数 (0〜7、0.5 刻み)\n限界突破の上限 (3 / 5 / 7) を超える分は上限にそろえます");
            if (kh.Open(hearts, hearts) >= 0 && hearts >= 0.0f && hearts <= 7.0f) {
                v = (u32)(hearts * 2.0f + 0.5f) * snack::PointsPerHalfHeart;
                ok = true;
                label = "ハート " + HeartsText(v);
            }
        }
    }
    const std::string item = what == SnackBulk::Kind ? "スナック" : "きずな";
    if (ok) ok = UiMessage("所持スナック " + std::to_string(owned.size()) + " 体の\n" + item + " を\n" + label + "\nにします。よろしいですか？", true);
    u32 done = 0, failed = 0;
    if (ok) {
        acc.Refresh();
        for (const SnackSlot &ss : owned) {
            SnackSlot n = ss;
            if (what == SnackBulk::Kind) n.rec.Set32(snack::ParamId, v);
            else {
                const u32 cap = KizunaCapFor(n.rec.Limit());
                n.rec.SetKizuna(toCap ? cap : std::min(v, cap));
            }
            if (n.rec.raw == ss.rec.raw) { ++done; continue; }
            if (acc.Write(n)) ++done; else ++failed;
        }
    }
    ReleaseEditorMemory();
    if (ok)
        MessageBox(item + " 一括変更: " + std::to_string(done) + " 体" + (failed ? "（失敗 " + std::to_string(failed) + " 体）" : std::string()))();
}

// ---------- 出現モンスター変更 ----------
namespace {
GridState g_spawnState{ 0, 1, "" };

void PickSpawn(std::vector<u32> &list, size_t limit)
{
    std::vector<GridCell> cells;
    for (const TableEntry &e : Assets().t.snack.All()) {
        if (Group(&e) == 3) continue;                              // 図鑑外は敵として作れるか分からない
        GridCell g;
        g.id = e.id;
        g.search = FoldForSearch(e.name + " " + ExtraStr(&e, col::SYomi) + " " + e.category + " "
                                 + TribeName(ExtraInt(&e, col::STribe)) + " " + Hex8(e.id));
        cells.push_back(g);
    }
    GridSpec sp = SnackGridSpec();
    sp.title = "出現モンスター変更";
    sp.unit = "体";
    sp.subBar = true;
    sp.fromName = "出現リスト";
    sp.tabs = { "人物", "モンスター", "ボス" };
    sp.third = "B閉じる";

    constexpr int kCols = 10, kPitch = 37, kX = 16, kY = 34;
    bool onTop = false;
    int cur = 0;
    std::string message;
    GridHooks hk;
    hk.drawCell = [](Canvas &c, const GridCell &g, int x, int y) { DrawFace(c, g.id, x + 1, y + 1); };
    hk.less = [](const GridCell &a, const GridCell &b, int s) { return SnackLess(a.id, b.id, s); };
    hk.inTab = [](const GridCell &g, int tab) {
        const TableEntry *e = SE(g.id);
        if (tab == 2) return IsBoss(e);
        return !IsBoss(e) && Kind(e) == (tab == 0 ? 1 : 2);
    };
    hk.name = [](const GridCell &g) { return SnackName(g.id); };
    hk.onPick = [&](const GridCell &g) {
        onTop = false;
        if (list.size() >= limit) { message = std::to_string(limit) + "体まで"; return; }
        list.push_back(g.id);
        cur = (int)list.size() - 1;
        message = "追加: " + SnackName(g.id);
    };
    hk.away = [&]() { return onTop; };
    hk.keys = [&](const Input &in, bool topRow) {
        if (in.tap) onTop = false;
        if (!onTop) {
            if (!(in.pressed & Key::DPadUp) || !topRow || list.empty()) return false;
            onTop = true;
            message.clear();
            return true;
        }
        const int n = (int)list.size();
        if (in.pressed != 0) message.clear();
        if (in.pressed & Key::A) {
            message = "消した: " + SnackName(list[cur]);
            list.erase(list.begin() + cur);
            if (cur >= n - 1) cur = std::max(0, n - 2);
            if (list.empty()) onTop = false;
        } else if (in.pressed & Key::B) onTop = false;
        else if (in.pressed & Key::DPadLeft) cur = (cur + n - 1) % n;
        else if (in.pressed & Key::DPadRight) cur = (cur + 1) % n;
        else if (in.pressed & Key::DPadUp) { if (cur >= kCols) cur -= kCols; }
        else if (in.pressed & Key::DPadDown) {
            if (cur / kCols == (n - 1) / kCols) onTop = false;
            else cur = std::min(cur + kCols, n - 1);
        }
        return in.pressed != 0;
    };
    hk.drawTop = [&](Canvas &top, const GridCell *, int) {
        const std::vector<u32> &v = list;
        top.Text(kX, 8, "出現リスト", pal::Text);
        top.TextR(384, 8, std::to_string(v.size()) + "体", pal::TextDim);
        for (size_t i = 0; i < v.size() && i < limit; ++i) {
            const Rect r{ kX + (int)(i % kCols) * kPitch, kY + (int)(i / kCols) * kPitch, 34, 34 };
            top.Fill(r, pal::CellFill);
            top.Box(r, pal::CellEdge);
            DrawFace(top, v[i], r.x + 1, r.y + 1);
            if (onTop && (int)i == cur) top.Box({ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, pal::Focus, 2);
        }
        if (v.empty()) top.TextC({ kX, kY, 368, 100 }, "空なので、元のモンスターが出ます", pal::TextDim);
        const std::string line = !message.empty() ? message : onTop ? SnackName(list[cur]) : std::string();
        top.Text(kX, 186, FitText(line, 368), { 232, 160, 30 });
        top.Text(kX, 208, onTop ? "A: 消す　↓ か B: 下画面へ" : !list.empty() ? "A かタッチ: 追加　一番上の段で↑: 消す物を選ぶ　B: 閉じる"
                                                             : "A かタッチ: 追加　B: 閉じる", pal::TextDim);
    };
    RunGrid(sp, hk, cells, g_spawnState, 0);
}
} // namespace

bool EditSpawnList(std::vector<u32> &list, size_t limit)
{
    if (!EnsureEditorMemory()) return false;
    const EditorOpen open;
    Assets().Load();
    if (!Assets().t.snack.Loaded()) { LoadingDone(); MessageBox("snack.csv が読めません: " + std::string(kDataDir))(); ReleaseEditorMemory(); return false; }
    PickSpawn(list, limit);
    ReleaseEditorMemory();
    return true;
}

bool PickSnackForGet(u32 current, u32 &out, std::string &name, bool model)
{
    if (!EnsureEditorMemory()) return false;
    const EditorOpen open;
    Assets().Load();
    const bool ok = PickSnackKind(current, out, true, model);
    if (ok) name = SnackName(out);
    ReleaseEditorMemory();
    return ok;
}

} // namespace sw
