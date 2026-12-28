// C++ / GridPicker.cpp / CTRPF 3gx / Snack World
#include "GridPicker.hpp"
#include "JaraSearch.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>

using namespace CTRPluginFramework;

namespace sw {

namespace {

bool Matches(const GridCell &c, const std::vector<std::string> &words)
{
    for (const std::string &w : words)
        if (c.search.find(w) == std::string::npos) return false;
    return true;
}

std::vector<std::string> Words(const std::string &q)
{
    std::vector<std::string> out;
    const std::string f = FoldForSearch(q);         // also removes spaces, so split the raw query first
    size_t p = 0;
    while (p < q.size()) {
        size_t e = q.find(' ', p);
        if (e == std::string::npos) e = q.size();
        const std::string w = FoldForSearch(q.substr(p, e - p));
        if (!w.empty()) out.push_back(w);
        p = e + 1;
    }
    if (out.empty() && !f.empty()) out.push_back(f);
    return out;
}

} // namespace

GridResult RunGrid(const GridSpec &sp, const GridHooks &hk, const std::vector<GridCell> &cells, GridState &st,
                   u32 currentId)
{
    const int per = sp.cols * sp.rows;
    const bool hasTabs = !sp.tabs.empty();
    const int tabRowY = 196, btnY = 215;
    const Rect bL{ 12, tabRowY, 23, 17 }, bField{ 38, tabRowY, 123, 17 }, bR{ 164, tabRowY, 23, 17 };
    const Rect pill{ 192, tabRowY, 117, 17 };
    const Rect btn[3] = { { 12, btnY, 95, 18 }, { 112, btnY, 95, 18 }, { 212, btnY, 97, 18 } };
    const Rect closeR{ 289, 8, 20, 17 };

    std::vector<int> view;            // indices into cells, filtered + sorted
    int cursor = 0, tabTotal = 0;
    auto rebuild = [&](u32 keepId) {
        view.clear();
        tabTotal = 0;
        const std::vector<std::string> words = Words(st.query);
        for (int i = 0; i < (int)cells.size(); ++i) {
            if (hasTabs && hk.inTab && !hk.inTab(cells[i], st.tab)) continue;
            ++tabTotal;
            if (!words.empty() && !Matches(cells[i], words)) continue;
            view.push_back(i);
        }
        std::stable_sort(view.begin(), view.end(), [&](int a, int b) {
            if (cells[a].tail != cells[b].tail) return !cells[a].tail;
            return hk.less ? hk.less(cells[a], cells[b], st.sort) : a < b;
        });
        cursor = 0;
        for (int k = 0; k < (int)view.size(); ++k) if (cells[view[k]].id == keepId && keepId) { cursor = k; break; }
    };
    rebuild(currentId);

    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    auto cellRect = [&](int slotInPage) {
        const int col = slotInPage / sp.rows, row = slotInPage % sp.rows;
        return Rect{ sp.ox + col * sp.pitchX, sp.oy + row * sp.pitchY, sp.cellW, sp.cellH };
    };
    auto focusedId = [&]() { return view.empty() ? 0u : cells[view[cursor]].id; };

    for (;;) {
        const Input in = Input::Poll();
        const int pages = std::max(1, ((int)view.size() + per - 1) / per);
        int page = view.empty() ? 0 : cursor / per;
        const int before = cursor;
        auto gotoPage = [&](int p) {
            p = (p % pages + pages) % pages;
            const int inPage = cursor % per;
            cursor = std::min(p * per + inPage, (int)view.size() - 1);
            if (cursor < 0) cursor = 0;
        };
        auto search = [&]() {
            std::string q = st.query;
            if (InputText("検索 (名前・よみ・種類)", q)) { st.query = q; rebuild(focusedId()); }
            rd.Mark();
        };
        auto idInput = [&](GridResult &r) {
            Keyboard k("IDを16進で入力");
            k.IsHexadecimal(true);
            u32 v = focusedId();
            rd.Mark();
            if (k.Open(v, v) < 0) return false;
            r.kind = GridResult::IdInput; r.id = v;
            for (int i = 0; i < (int)cells.size(); ++i) if (cells[i].id == v) r.index = i;
            return true;
        };
        auto nextSort = [&]() { if (!sp.sorts.empty()) { st.sort = (st.sort + 1) % (int)sp.sorts.size(); rebuild(focusedId()); } };
        auto tab = [&](int d) {
            if (!hasTabs) return;
            st.tab = (st.tab + d + (int)sp.tabs.size()) % (int)sp.tabs.size();
            rebuild(focusedId());
        };

        GridResult res;
        const bool used = hk.keys && hk.keys(in, view.empty() || cursor % per % sp.rows == 0);
        const u32 pressed = used ? 0 : in.pressed;
        if (used) rd.Mark();
        if (pressed & Key::B) {
            if (!st.query.empty()) { st.query.clear(); rebuild(focusedId()); rd.Mark(); }
            else return res;
        }
        if ((pressed & Key::A) && !view.empty() && hk.onPick) { hk.onPick(cells[view[cursor]]); rd.Mark(); }
        else if ((pressed & Key::A) && !view.empty()) { res.kind = GridResult::Picked; res.index = view[cursor]; res.id = focusedId(); return res; }
        if (pressed & Key::Y) { nextSort(); rd.Mark(); }
        if (pressed & Key::X) search();
        if ((pressed & Key::Select) && sp.third == "ID入力" && idInput(res)) return res;
        if (pressed & Key::L) { tab(-1); rd.Mark(); }
        if (pressed & Key::R) { tab(+1); rd.Mark(); }
        if (!view.empty()) {
            const int inPage = cursor % per, col = inPage / sp.rows, row = inPage % sp.rows;
            if (pressed & Key::DPadUp && row > 0) --cursor;
            if (pressed & Key::DPadDown && row < sp.rows - 1 && cursor + 1 < (int)view.size()) ++cursor;
            if (pressed & Key::DPadLeft) {
                if (col > 0) cursor -= sp.rows;
                else { cursor = ((page - 1 + pages) % pages) * per + (sp.cols - 1) * sp.rows + row; }
            }
            if (pressed & Key::DPadRight) {
                if (col < sp.cols - 1 && cursor + sp.rows < (int)view.size()) cursor += sp.rows;
                else if (col == sp.cols - 1 || cursor + sp.rows >= (int)view.size()) cursor = ((page + 1) % pages) * per + row;
            }
            cursor = std::max(0, std::min(cursor, (int)view.size() - 1));
        }
        if (in.tap) {
            const int x = in.tx, y = in.ty;
            if (closeR.Hit(x, y)) return res;
            if (sp.leftArrow.Hit(x, y)) gotoPage(page - 1);
            else if (sp.rightArrow.Hit(x, y)) gotoPage(page + 1);
            else if (pill.Hit(x, y)) nextSort();
            else if (hasTabs && bL.Hit(x, y)) tab(-1);
            else if (hasTabs && bR.Hit(x, y)) tab(+1);
            else if (btn[0].Hit(x, y)) nextSort();
            else if (btn[1].Hit(x, y)) search();
            else if (btn[2].Hit(x, y)) {
                if (sp.third == "ID入力") { if (idInput(res)) return res; }
                else return res;
            } else {
                for (int s = 0; s < per; ++s) {
                    const int k = page * per + s;
                    if (k < (int)view.size() && cellRect(s).Hit(x, y)) {
                        if (hk.onPick) { cursor = k; hk.onPick(cells[view[k]]); break; }
                        res.kind = GridResult::Picked; res.index = view[k]; res.id = cells[view[k]].id;
                        return res;
                    }
                }
            }
            rd.Mark();
        }
        if (cursor != before) rd.Mark();

        if (!rd.Need()) { EndFrame(); continue; }

        // ---------- bottom ----------
        page = view.empty() ? 0 : cursor / per;
        DrawWindow(bot);
        const std::string count = st.query.empty() ? std::to_string(view.size()) + sp.unit
                                : std::to_string(view.size()) + "/" + std::to_string(tabTotal) + sp.unit;
        DrawHeaderBar(bot, sp.header, sp.title, count);
        if (sp.subBar) {
            const Rect sb{ 8, 28, 304, 17 };
            bot.Fill(sb, pal::SubFill);
            bot.Box(sb, pal::SubEdge);
            const std::string from = sp.fromName;
            bot.Text(13, 29, from, { 128, 120, 116 });
            const std::string to = view.empty() ? std::string() : (hk.name ? hk.name(cells[view[cursor]]) : std::string());
            bot.Text(13 + TextWidth(from) + 2, 29, FitText("→ " + to, 290 - TextWidth(from)), { 232, 160, 30 });
        }
        for (int s = 0; s < per; ++s) {
            const Rect r = cellRect(s);
            bot.Fill(r, pal::CellFill);
            bot.Box(r, pal::CellEdge);
            const int k = page * per + s;
            if (k >= (int)view.size()) continue;
            const GridCell &c = cells[view[k]];
            if (hk.drawCell) hk.drawCell(bot, c, r.x, r.y);
            if (currentId && c.id == currentId) bot.Disc(r.R() - 5, r.y + 4, 3, pal::Green);
        }
        if (!view.empty() && hk.away && hk.away()) {
        } else if (!view.empty()) {
            const Rect r = cellRect(cursor % per);
            bot.Box({ r.x - 2, r.y - 2, r.w + 4, r.h + 4 }, sp.cursor, 2);
        } else {
            bot.TextC({ sp.ox, sp.oy + sp.pitchY, sp.cols * sp.pitchX, 20 }, st.query.empty() ? "なし" : "「" + st.query + "」に一致なし", pal::TextDim);
        }
        DrawArrow(bot, sp.leftArrow, true);
        DrawArrow(bot, sp.rightArrow, false);
        DrawScroll(bot, sp.scroll, (float)page / pages, (float)(page + 1) / pages);
        if (hasTabs) {
            DrawButton(bot, bL, "L");
            bot.Fill(bField, pal::FieldGrey);
            bot.Box(bField, { 150, 150, 150 });
            bot.TextC(bField, "種類: " + sp.tabs[st.tab], { 90, 90, 92 });
            DrawButton(bot, bR, "R");
        }
        if (!sp.note.empty()) bot.Text(14, 182, sp.note, { 96, 96, 104 });
        if (!sp.sorts.empty()) DrawSortPill(bot, pill, sp.sorts[st.sort], (int)sp.sorts.size(), st.sort, sp.cursor);
        DrawButton(bot, btn[0], "Y 並び替え");
        DrawButton(bot, btn[1], st.query.empty() ? "X 検索" : FitText("X " + st.query, 88));
        DrawButton(bot, btn[2], sp.third);
        bot.Present(OSD::GetBottomScreen());

        // ---------- top ----------
        top.Clear(pal::Black);
        if (hk.drawTop) hk.drawTop(top, view.empty() ? nullptr : &cells[view[cursor]], st.sort);
        top.Present(OSD::GetTopScreen());
        rd.Done();
        EndFrame();
    }
}

} // namespace sw
