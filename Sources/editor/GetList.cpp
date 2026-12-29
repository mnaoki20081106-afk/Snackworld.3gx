// C++ / GetList.cpp / CTRPF 3gx / Snack World
#include "GetList.hpp"
#include "EditorCommon.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>

using namespace CTRPluginFramework;

namespace sw {
namespace {
constexpr int kCols = 3, kRows = 12;
constexpr Rgb kWarn{ 255, 90, 80 };

Rgb ListColor(int rare)
{
    static const Rgb k[] = { { 0x8D, 0x98, 0x8E }, { 0xF0, 0xC3, 0x4B }, { 0xEC, 0xE5, 0xE8 }, { 0xDC, 0x80, 0x98 }, { 0x77, 0x57, 0x97 } };
    return k[std::max(0, std::min(rare, 4))];
}

struct View {                     // 1 ページの並べ方
    int w, h, cols, rows;
    int PerPage() const { return cols * rows; }
};
const View kNames{ 132, 18, kCols, kRows };
View IconView(int size) { return size <= 32 ? View{ 40, 40, 10, 6 } : View{ 50, 48, 8, 5 }; }
bool sNames = false;              // 前に見た方で開く

std::string Num(u32 n) { return std::to_string(n); }

void DrawIcons(Canvas &top, const std::vector<GetItem> &items, int page, const View &v, SpritePack &icons, int size)
{
    top.Clear(pal::Black);
    for (int i = 0; i < v.PerPage(); ++i) {
        const size_t at = (size_t)page * v.PerPage() + i;
        if (at >= items.size()) break;
        const Rect r{ v.w * (i % v.cols) + 1, v.h * (i / v.cols) + 1, v.w - 2, v.h - 2 };
        top.Fill(r, pal::CellFill);
        if (const Sprite *s = icons.Get(Hex8(items[at].id))) top.Blit(s, r.x + (r.w - size) / 2, r.y + (r.h - size) / 2);
        else top.TextC(r, "?", pal::Text);
        top.Box(r, ListColor(items[at].rare), 2);              // 枠 = レア度の色
    }
}

void DrawNames(Canvas &top, const std::vector<GetItem> &items, int page)
{
    top.Clear(pal::Black);
    for (int i = 0; i < kNames.PerPage(); ++i) {
        const size_t at = (size_t)page * kNames.PerPage() + i;
        if (at >= items.size()) break;
        top.Text(6 + 132 * (i / kRows), 12 + 18 * (i % kRows), FitText(items[at].name, 128), ListColor(items[at].rare));
    }
}

bool Ask(const std::string &title, const std::string &what, const std::vector<GetItem> &items, const std::vector<GetRoom> &rooms,
         SpritePack &icons, int size)
{
    enum { No, Yes, Prev, Next, Mode, Count };
    static const Rect R[Count] = { { 12, 211, 145, 21 }, { 163, 211, 147, 21 }, { 92, 186, 24, 20 }, { 204, 186, 24, 20 }, { 236, 186, 74, 20 } };
    const bool canIcon = icons.Loaded();
    bool names = sNames || !canIcon, drawTop = true;
    View v = names ? kNames : IconView(size);
    auto pageCount = [&]() { return std::max(1, (int)((items.size() + v.PerPage() - 1) / v.PerPage())); };
    int pages = pageCount();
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
        if (in.pressed & Key::Y) act = Mode;
        if (act == Mode && canIcon) {
            const int first = page * v.PerPage();              // 今見ている物があるページのまま
            sNames = names = !names;
            v = names ? kNames : IconView(size);
            pages = pageCount();
            page = first / v.PerPage();
            drawTop = true;
            rd.Mark();
        }
        if (act == Prev) turn = -1;
        if (act == Next) turn = 1;
        if (turn) { page = (page + turn + pages) % pages; drawTop = true; rd.Mark(); }
        if (act == No) return false;
        if (act == Yes) {
            if (over == 0) return true;
            if (room == 0) UiMessage("空きがありません。\n" + what + "を減らしてから\n実行してください");
            else if (UiMessage("空きが " + Num(over) + " 枠足りません。\nレア度の高い物から入手します。\n入らない分は入手できません。\n実行しますか？", true)) return true;
            focus = No;
            rd.Mark();
        }
        if (rd.Need()) {
            if (drawTop) {                                     // 絵は SD から読むので、ページが変わった時だけ描く
                if (names) DrawNames(top, items, page);
                else DrawIcons(top, items, page, v, icons, size);
                drawTop = false;
            }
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
            if (canIcon) DrawButton(bot, R[Mode], names ? "Y アイコン" : "Y 名前");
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

bool ConfirmGet(const std::string &title, const std::string &what, const std::vector<GetItem> &items, const std::vector<GetRoom> &rooms,
                const char *pack, int size)
{
    if (!EnsureEditorMemory(500u * 1024)) return false;   // 上画面 188 KB + 下画面 150 KB + 絵の目次
    SpritePack icons{ 2 };
    icons.Open(std::string(kDataDir) + pack);
    Process::Pause();
    const bool ok = Ask(title, what, items, rooms, icons, size);
    Process::Play();
    ReleaseEditorMemory();
    return ok;
}

} // namespace sw
