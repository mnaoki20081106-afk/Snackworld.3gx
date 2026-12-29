// C++ / GetList.cpp / CTRPF 3gx / Snack World
#include "GetList.hpp"
#include "EditorCommon.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>

using namespace CTRPluginFramework;

namespace sw {
namespace {
constexpr int kCols = 3, kRows = 12, kPerPage = kCols * kRows;
constexpr Rgb kWarn{ 255, 90, 80 };

Rgb ListColor(int rare)
{
    static const Rgb k[] = { { 0x8D, 0x98, 0x8E }, { 0xF0, 0xC3, 0x4B }, { 0xEC, 0xE5, 0xE8 }, { 0xDC, 0x80, 0x98 }, { 0x77, 0x57, 0x97 } };
    return k[std::max(0, std::min(rare, 4))];
}

std::string Num(u32 n) { return std::to_string(n); }

void DrawNames(Canvas &top, const std::vector<GetItem> &items, int page)
{
    top.Clear(pal::Black);
    for (int i = 0; i < kPerPage; ++i) {
        const size_t at = (size_t)page * kPerPage + i;
        if (at >= items.size()) break;
        top.Text(6 + 132 * (i / kRows), 12 + 18 * (i % kRows), FitText(items[at].name, 128), ListColor(items[at].rare));
    }
}

bool Ask(const std::string &title, const std::string &what, const std::vector<GetItem> &items, const std::vector<GetRoom> &rooms)
{
    enum { No, Yes, Prev, Next, Count };
    static const Rect R[Count] = { { 12, 211, 145, 21 }, { 163, 211, 147, 21 }, { 92, 186, 24, 20 }, { 204, 186, 24, 20 } };
    const int pages = std::max(1, (int)((items.size() + kPerPage - 1) / kPerPage));
    u32 byRare[5] = {}, over = 0, room = 0;
    for (const GetItem &g : items) ++byRare[std::max(0, std::min(g.rare, 4))];
    for (const GetRoom &g : rooms) {
        if (g.need > g.free) over += g.need - g.free;
        room += std::min(g.need, g.free);
    }
    Canvas bot(320, 240), top(400, 240);
    Redraw rd;
    int page = 0, focus = No;
    for (;;) {
        const Input in = Input::Poll();
        int act = -1, turn = 0;
        if (in.pressed & (Key::DPadLeft | Key::DPadRight)) { focus = focus == No ? Yes : No; rd.Mark(); }
        if (in.pressed & (Key::DPadDown | Key::R)) turn = 1;
        if (in.pressed & (Key::DPadUp | Key::L)) turn = -1;
        if (in.pressed & Key::A) act = focus;
        if (in.pressed & Key::B) act = No;
        if (in.tap) for (int i = 0; i < Count; ++i) if (R[i].Hit(in.tx, in.ty)) act = i;
        if (act == Prev) turn = -1;
        if (act == Next) turn = 1;
        if (turn) { page = (page + turn + pages) % pages; rd.Mark(); }
        if (act == No) return false;
        if (act == Yes) {
            if (over == 0) return true;
            if (room == 0) UiMessage("空きがありません。\n" + what + "を減らしてから\n実行してください");
            else if (UiMessage("空きが " + Num(over) + " 枠足りません。\nレア度の高い物から入手します。\n入らない分は入手できません。\n実行しますか？", true)) return true;
            focus = No;
            rd.Mark();
        }
        if (rd.Need()) {
            DrawNames(top, items, page);
            top.Present(OSD::GetTopScreen());
            bot.Clear(pal::Black);
            DrawWindow(bot);
            DrawTitle(bot, title, 180);
            bot.TextR(308, 11, Num(items.size()) + "種類", pal::Unsaved);
            bot.Text(14, 34, "持っていない" + what + "です。", pal::Text);
            bot.Text(14, 52, "これらを入手します。よろしいですか？", pal::Text);
            int n = 0;
            for (int r = 4; r >= 0; --r) {
                if (byRare[r] == 0) continue;
                const int x = 14 + 149 * (n % 2), y = 76 + 18 * (n / 2);
                bot.Text(x, y, std::string(RarityName(r)) + " " + Num(byRare[r]), ListColor(r));
                ++n;
            }
            int y = 80 + 18 * ((n + 1) / 2);
            for (const GetRoom &g : rooms) {
                const bool shortOf = g.need > g.free;
                bot.Text(14, y, (g.part.empty() ? "" : g.part + "：") + "必要 " + Num(g.need) + "　空き " + Num(g.free)
                         + (shortOf ? "　足りません" : ""), shortOf ? kWarn : pal::Green);
                y += 17;
            }
            DrawArrow(bot, R[Prev], true);
            DrawArrow(bot, R[Next], false);
            bot.TextC({ 116, 186, 88, 20 }, Num(page + 1) + " / " + Num(pages), pal::Text);
            DrawButton(bot, R[No], "いいえ");
            DrawButton(bot, R[Yes], "はい");
            DrawFocus(bot, R[focus]);
            bot.Present(OSD::GetBottomScreen());
            rd.Done();
        }
        EndFrame();
    }
}
} // namespace

void SortByRare(std::vector<GetItem> &items)
{
    std::stable_sort(items.begin(), items.end(), [](const GetItem &a, const GetItem &b) { return a.rare > b.rare; });
}

bool ConfirmGet(const std::string &title, const std::string &what, const std::vector<GetItem> &items, const std::vector<GetRoom> &rooms)
{
    if (!EnsureEditorMemory(300u * 1024)) return false;
    Process::Pause();
    const bool ok = Ask(title, what, items, rooms);
    Process::Play();
    ReleaseEditorMemory();
    return ok;
}

} // namespace sw
