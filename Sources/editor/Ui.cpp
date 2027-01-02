// C++ / Ui.cpp / CTRPF 3gx
#include "Ui.hpp"
#include "HeapRoom.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/System/Screen.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace CTRPluginFramework;

namespace sw {

Rgb RarityColor(int r)
{
    static const Rgb k[5] = { { 185, 185, 190 }, { 120, 196, 250 }, { 222, 170, 40 }, { 250, 120, 170 }, { 196, 130, 255 } };
    return k[r < 0 ? 0 : r > 4 ? 4 : r];
}

int TextWidth(const std::string &s) { return (int)Renderer::GetTextSize(s.c_str()); } // 描画と同じ Renderer のフォントで測る

std::string FitText(const std::string &s, int maxW)
{
    if (TextWidth(s) <= maxW) return s;
    const std::string dots = "…";
    std::string out = s;
    while (!out.empty()) {
        size_t n = out.size() - 1;                         // drop one UTF-8 code point
        while (n > 0 && ((u8)out[n] & 0xC0) == 0x80) --n;
        out.erase(n);
        if (TextWidth(out + dots) <= maxW) return out + dots;
    }
    return dots;
}

// RGB565, the format CTRPF's own screens use while the game is paused
static u16 Pack(Rgb c) { return (u16)(((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3)); }
static Rgb Unpack(u16 v)
{
    const u8 r = (u8)((v >> 11) & 0x1F), g = (u8)((v >> 5) & 0x3F), b = (u8)(v & 0x1F);
    return { (u8)((r << 3) | (r >> 2)), (u8)((g << 2) | (g >> 4)), (u8)((b << 3) | (b >> 2)) };
}

namespace {
u32 g_canvasEpoch = 0;
struct SharedBuf { int w = 0, h = 0; std::vector<u16> px; };
SharedBuf g_bufs[3];

// nullptr when the heap has no room for it (the canvas then shows only its Clear colour and text, no crash)
u16 *SharedPixels(int w, int h)
{
    for (SharedBuf &b : g_bufs)
        if (b.w == w && b.h == h) return b.px.data();
    if (!HeapRoom((size_t)w * h * 2)) return nullptr;
    for (SharedBuf &b : g_bufs)
        if (b.px.empty()) { b.w = w; b.h = h; b.px.assign((size_t)w * h, 0); return b.px.data(); }
    // more than 3 sizes never happens in this editor; reuse the last slot
    SharedBuf &b = g_bufs[2];
    b.w = w; b.h = h; b.px.assign((size_t)w * h, 0);
    return b.px.data();
}
} // namespace

u32 CanvasEpoch() { return g_canvasEpoch; }

void ReleaseCanvasBuffers()
{
    for (SharedBuf &b : g_bufs) { b.w = b.h = 0; std::vector<u16>().swap(b.px); }
}

// The buffer is taken only when something is drawn into it (Fill / Box / Blit / Tiny ...). A canvas that only gets
// Clear + Text (the top screen: label rows) never takes one; Present fills the screen with the Clear colour instead.
Canvas::Canvas(int w, int h) : _w(w), _h(h) {}
u16 *Canvas::Px()
{
    if (!_px) {
        _px = SharedPixels(_w, _h);
        if (_px) std::fill(_px, _px + (size_t)_w * _h, Pack(_bg));
    }
    return _px;
}
Canvas::~Canvas() { ++g_canvasEpoch; }

void Canvas::Clear(Rgb c)
{
    _bg = c;
    if (_px) std::fill(_px, _px + (size_t)_w * _h, Pack(c));
    _text.clear();
}

void Canvas::Put(int x, int y, Rgb c)
{
    if (x < 0 || y < 0 || x >= _w || y >= _h) return;
    if (u16 *px = Px()) px[(size_t)y * _w + x] = Pack(c);
}

void Canvas::Mix(int x, int y, Rgb c, u8 a)
{
    if (x < 0 || y < 0 || x >= _w || y >= _h || !a) return;
    u16 *const px = Px();
    if (!px) return;
    u16 &d = px[(size_t)y * _w + x];
    if (a == 255) { d = Pack(c); return; }
    const Rgb o = Unpack(d);
    d = Pack({ (u8)((c.r * a + o.r * (255 - a)) / 255), (u8)((c.g * a + o.g * (255 - a)) / 255), (u8)((c.b * a + o.b * (255 - a)) / 255) });
}

void Canvas::Fill(const Rect &r, Rgb c)
{
    const int x0 = std::max(0, r.x), y0 = std::max(0, r.y), x1 = std::min(_w, r.R()), y1 = std::min(_h, r.B());
    if (x1 <= x0) return;
    const u16 v = Pack(c);
    u16 *const px = Px();
    if (!px) return;
    for (int y = y0; y < y1; ++y) std::fill(px + (size_t)y * _w + x0, px + (size_t)y * _w + x1, v);
}

void Canvas::HLine(int x, int y, int w, Rgb c) { Fill({ x, y, w, 1 }, c); }
void Canvas::VLine(int x, int y, int h, Rgb c) { Fill({ x, y, 1, h }, c); }

void Canvas::Box(const Rect &r, Rgb c, int t)
{
    for (int i = 0; i < t; ++i) {
        HLine(r.x + i, r.y + i, r.w - 2 * i, c);
        HLine(r.x + i, r.B() - 1 - i, r.w - 2 * i, c);
        VLine(r.x + i, r.y + i, r.h - 2 * i, c);
        VLine(r.R() - 1 - i, r.y + i, r.h - 2 * i, c);
    }
}

void Canvas::Disc(int cx, int cy, int r, Rgb c)
{
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x) {
            const float d = std::sqrt((float)(x * x + y * y)) - (float)r + 0.5f;
            if (d <= 0) Put(cx + x, cy + y, c);
            else if (d < 1) Mix(cx + x, cy + y, c, (u8)(255 * (1 - d)));
        }
}

void Canvas::Blit(const Sprite *s, int x, int y, Mode m, Rgb tint, const Rect *clip, int sx, int sy, int sw, int sh)
{
    if (!s) return;
    if (sw < 0) sw = s->w - sx;
    if (sh < 0) sh = s->h - sy;
    for (int j = 0; j < sh; ++j)
        for (int i = 0; i < sw; ++i) {
            const int dx = x + i, dy = y + j;
            if (clip && !clip->Hit(dx, dy)) continue;
            const u32 k = (u32)(sy + j) * s->w + (u32)(sx + i);
            const u8 a = s->A(k);
            if (!a) continue;
            Rgb c{ s->R(k), s->G(k), s->B(k) };
            switch (m) {
            case Mode::Normal: break;
            case Mode::Grey: {
                const u8 l = (u8)((c.r * 77 + c.g * 150 + c.b * 29) >> 8);
                c = { (u8)(40 + l * 45 / 100), (u8)(40 + l * 45 / 100), (u8)(42 + l * 45 / 100) };
                break;
            }
            case Mode::Tint: c = tint; break;
            case Mode::Outline: {
                auto solid = [&](int u, int v) {
                    if (u < 0 || v < 0 || u >= s->w || v >= s->h) return false;
                    return s->A((u32)v * s->w + (u32)u) > 96;
                };
                const int u = sx + i, v = sy + j;
                if (a <= 96 || (solid(u - 1, v) && solid(u + 1, v) && solid(u, v - 1) && solid(u, v + 1))) continue;
                c = tint;
                break;
            }
            }
            Mix(dx, dy, c, m == Mode::Outline ? 255 : a);
        }
}

void Canvas::Raw(int x, int y, int w, int h, const u16 *src, int dim)
{
    u16 *const px = src ? Px() : nullptr;
    if (!px) return;
    for (int j = std::max(0, -y); j < h && y + j < _h; ++j)
        for (int i = std::max(0, -x); i < w && x + i < _w; ++i) {
            const u32 v = src[j * w + i];
            px[(size_t)(y + j) * _w + x + i] = dim >= 256 ? (u16)v
                : (u16)((((v >> 11) * dim >> 8) << 11) | (((v >> 5 & 63) * dim >> 8) << 5) | ((v & 31) * dim >> 8));
        }
}

void Canvas::TextBig(int x, int y, const std::string &s, Rgb c) { if (!s.empty()) _text.push_back({ x, y, s, c, true }); }

void Canvas::Text(int x, int y, const std::string &s, Rgb c) { if (!s.empty()) _text.push_back({ x, y, s, c }); }

void Canvas::TextC(const Rect &r, const std::string &s, Rgb c)
{
    const std::string t = FitText(s, r.w - 4);
    Text(r.x + (r.w - TextWidth(t)) / 2, r.y + (r.h - 16) / 2, t, c);
}

void Canvas::TextR(int right, int y, const std::string &s, Rgb c) { Text(right - TextWidth(s), y, s, c); }

// ---- tiny font ----
namespace {
struct Glyph { char ch; const char *rows[7]; };
const Glyph kTiny[] = {
    { '0', { ".##.", "#..#", "#..#", "#..#", "#..#", "#..#", ".##." } },
    { '1', { ".#..", "##..", ".#..", ".#..", ".#..", ".#..", "###." } },
    { '2', { ".##.", "#..#", "...#", "..#.", ".#..", "#...", "####" } },
    { '3', { "###.", "...#", "...#", ".##.", "...#", "...#", "###." } },
    { '4', { "..#.", ".##.", "#.#.", "#.#.", "####", "..#.", "..#." } },
    { '5', { "####", "#...", "###.", "...#", "...#", "#..#", ".##." } },
    { '6', { ".##.", "#...", "###.", "#..#", "#..#", "#..#", ".##." } },
    { '7', { "####", "...#", "..#.", "..#.", ".#..", ".#..", ".#.." } },
    { '8', { ".##.", "#..#", "#..#", ".##.", "#..#", "#..#", ".##." } },
    { '9', { ".##.", "#..#", "#..#", "#..#", ".###", "...#", ".##." } },
    { '#', { ".#.#", ".#.#", "####", ".#.#", "####", ".#.#", ".#.#" } },
    { 'L', { "#...", "#...", "#...", "#...", "#...", "#...", "###." } },
    { 'v', { "....", "....", "#..#", "#..#", "#..#", ".##.", ".##." } },
    { 'S', { ".###", "#...", "#...", ".##.", "...#", "...#", "###." } },
    { 'E', { "####", "#...", "#...", "###.", "#...", "#...", "####" } },
    { 'T', { "###.", ".#..", ".#..", ".#..", ".#..", ".#..", ".#.." } },
    { '/', { "...#", "...#", "..#.", "..#.", ".#..", "#...", "#..." } },
};
const Glyph *FindTiny(char ch)
{
    for (const Glyph &g : kTiny) if (g.ch == ch) return &g;
    return nullptr;
}
int TinyAdv(char ch) { return ch == '1' || ch == 'L' || ch == 'T' ? 4 : 5; }
}

int Canvas::TinyWidth(const std::string &s)
{
    int w = 0;
    for (char ch : s) w += TinyAdv(ch);
    return w ? w - 1 : 0;
}

void Canvas::Tiny(int x, int y, const std::string &s, Rgb fg, Rgb outline)
{
    for (int pass = 0; pass < 2; ++pass) {
        int cx = x;
        for (char ch : s) {
            const Glyph *g = FindTiny(ch);
            if (g)
                for (int r = 0; r < 7; ++r)
                    for (int k = 0; k < 4; ++k) {
                        if (g->rows[r][k] != '#') continue;
                        if (pass == 0) {
                            for (int oy = -1; oy <= 1; ++oy) for (int ox = -1; ox <= 1; ++ox) Put(cx + k + ox, y + r + oy, outline);
                        } else Put(cx + k, y + r, fg);
                    }
            cx += TinyAdv(ch);
        }
    }
}

// CTRPF 0.7.4 の Renderer で描く（日本語キーボードと同じ仕組み）。
// 一時停止中は CTRPF 専用の画面に描かれるので、閉じたあとゲームの画面に絵が残らない。
// 幅 400 は上画面、それ以外は下画面。引数の Screen は使わない
static bool sLoading = false;                      // 上画面に「読み込み中…」が出たまま

void Canvas::Present(const Screen &) const
{
    const bool top = _w >= 400;
    if (top) sLoading = false;
    Renderer::SetTarget(top ? TOP : BOTTOM);
    ScreenImpl *scr = top ? ScreenImpl::Top : ScreenImpl::Bottom;
    const int sw = top ? 400 : 320;
    if (!_px) {
        // nothing but Clear + Text: fill with the Clear colour (same pixels as a cleared buffer)
        const int w = std::min(_w, sw), h = std::min(_h, 240);
        if (scr && scr->GetFormat() == GSP_RGB565_OES && scr->GetBytesPerPixel() == 2) {
            const u16 v = Pack(_bg);
            for (int x = 0; x < w; ++x) {
                u16 *col = reinterpret_cast<u16 *>(scr->GetLeftFrameBuffer(x, 0));
                for (int y = 0; y < h; ++y) col[-y] = v;
            }
        } else {
            const Rgb c = Unpack(Pack(_bg));
            Renderer::DrawRect(0, 0, w, h, Color(c.r, c.g, c.b), true);
        }
    } else if (scr && scr->GetFormat() == GSP_RGB565_OES && scr->GetBytesPerPixel() == 2) {
        // paused CTRPF screen: 240-pixel columns, y grows towards lower addresses
        const int w = std::min(_w, sw), h = std::min(_h, 240);
        for (int x = 0; x < w; ++x) {
            u16 *col = reinterpret_cast<u16 *>(scr->GetLeftFrameBuffer(x, 0));
            const u16 *src = _px + x;
            for (int y = 0; y < h; ++y, src += _w) col[-y] = *src;
        }
    } else {
        for (int y = 0; y < _h && y < 240; ++y) {
            const u16 *row = _px + (size_t)y * _w;
            int x = 0;
            while (x < _w && x < sw) {
                int e = x + 1;
                while (e < _w && e < sw && row[e] == row[x]) ++e;
                const Rgb c = Unpack(row[x]);
                Renderer::DrawRect(x, y, e - x, 1, Color(c.r, c.g, c.b), true);
                x = e;
            }
        }
    }
    for (const TextCmd &t : _text) {
        if (t.y < 0 || t.y >= 240 || t.x >= sw) continue;
        int y = t.y;
        Renderer::DrawSysString(t.s.c_str(), std::max(0, t.x), y, sw, Color(t.c.r, t.c.g, t.c.b));
        if (!t.big || !scr || scr->GetFormat() != GSP_RGB565_OES || t.x < 0 || t.y + 32 > 240) continue;
        // 書いた字を、右下から順に 2 倍に広げる（読む前の所を上書きしない）
        const int w = std::min(TextWidth(t.s), (sw - t.x) / 2);
        for (int i = w - 1; i >= 0; --i) {
            const u16 *src = reinterpret_cast<u16 *>(scr->GetLeftFrameBuffer(t.x + i, t.y));
            u16 *a = reinterpret_cast<u16 *>(scr->GetLeftFrameBuffer(t.x + 2 * i, t.y)), *b = reinterpret_cast<u16 *>(scr->GetLeftFrameBuffer(t.x + 2 * i + 1, t.y));
            for (int j = 15; j >= 0; --j) { const u16 v = src[-j]; b[-2 * j] = b[-2 * j - 1] = v; a[-2 * j] = a[-2 * j - 1] = v; }
        }
    }
}

void EndFrame()
{
    Renderer::EndFrame();
}

namespace {
// 字だけなので、画面を描く場所（メモリ）は取らない
void FillScreens(const std::string &s)
{
    Canvas top(400, 240), bot(320, 240);
    Redraw rd;
    while (rd.Need() || Touch::IsDown()) {         // 2 回 = 表と裏の両方。指が離れるのも待つ
        Controller::Update();
        for (Canvas *c : { &top, &bot }) {
            c->Clear(pal::Black);
            c->Text((c->W() - TextWidth(s)) / 2, 112, s, { 255, 255, 255 });
            c->Present(c == &top ? OSD::GetTopScreen() : OSD::GetBottomScreen());
        }
        rd.Done();
        EndFrame();
    }
}
}

void LoadingScreen() { FillScreens("読み込み中…"); sLoading = true; }
void LoadingDone() { if (sLoading) FillScreens(""); }

// ---- widgets ----
void DrawWindow(Canvas &c)
{
    c.Clear(pal::Black);
    c.Fill({ 5, 5, 310, 230 }, pal::Bg);
    c.Box({ 4, 4, 312, 232 }, pal::FrameGrey);
    c.Box({ 6, 6, 308, 228 }, pal::FrameWhite);
}

void DrawTitle(Canvas &c, const std::string &title, int underlineRight)
{
    c.Text(14, 9, title, pal::Title);
    c.HLine(10, 25, underlineRight - 10, pal::FrameWhite);
}

static void Cross(Canvas &c, const Rect &r, Rgb col, int inset)
{
    const int n = std::min(r.w, r.h) - 2 * inset;
    const int x0 = r.x + (r.w - n) / 2, y0 = r.y + (r.h - n) / 2;
    for (int i = 0; i < n; ++i) {
        c.Fill({ x0 + i, y0 + i, 1, 1 }, col);
        c.Fill({ x0 + n - 1 - i, y0 + i, 1, 1 }, col);
    }
}

void DrawCloseBox(Canvas &c, const Rect &r)
{
    c.Box(r, pal::CloseRed);
    Cross(c, r, pal::CloseRed, 6);
}

void DrawCloseFilled(Canvas &c, const Rect &r)
{
    c.Fill(r, pal::CloseFill);
    Cross(c, r, { 250, 240, 240 }, 5);
}

void DrawButton(Canvas &c, const Rect &r, const std::string &label, bool enabled)
{
    c.Fill(r, pal::BtnFill);
    c.Box(r, pal::BtnEdge);
    if (!label.empty()) c.TextC(r, label, enabled ? pal::TextDark : Rgb{ 170, 170, 170 });
}

void DrawField(Canvas &c, const Rect &r)
{
    c.Fill(r, pal::BtnFill);
    c.HLine(r.x, r.B() - 1, r.w, { 116, 116, 116 });
    c.VLine(r.R() - 1, r.y, r.h, { 116, 116, 116 });
}

void DrawGroup(Canvas &c, const Rect &r, const std::string &title)
{
    c.Box(r, pal::FrameWhite);
    if (title.empty()) return;
    const int w = TextWidth(title);
    c.Fill({ r.x + 6, r.y - 1, w + 8, 3 }, pal::Bg);
    c.Text(r.x + 10, r.y - 8, title, pal::Title);
}

void DrawFocus(Canvas &c, const Rect &r) { c.Box(r, pal::Focus, 2); }

void DrawHeaderBar(Canvas &c, Rgb color, const std::string &title, const std::string &count)
{
    c.Fill({ 6, 6, 308, 20 }, color);
    c.Text(12, 8, FitText(title, 220), { 255, 255, 255 });
    c.TextR(277, 8, count, { 255, 255, 255 });
    DrawCloseFilled(c, { 289, 8, 20, 17 });
}

void DrawSortPill(Canvas &c, const Rect &r, const std::string &label, int count, int index, Rgb dot)
{
    c.Fill(r.Inset(1), pal::PillFill);
    c.Box(r, pal::PillEdge);
    // rounded look: knock out the corner pixels
    for (const auto &p : { std::pair<int, int>{ r.x, r.y }, { r.R() - 1, r.y }, { r.x, r.B() - 1 }, { r.R() - 1, r.B() - 1 } })
        c.Fill({ p.first, p.second, 1, 1 }, pal::Bg);
    c.TextC({ r.x, r.y - 2, r.w, r.h }, label, { 205, 205, 210 });
    const int span = (count - 1) * 7;
    const int x0 = r.x + r.w / 2 - span / 2 - 10, y = r.B() - 4;
    for (int i = 0; i < count; ++i) c.Disc(x0 + i * 7, y, 2, i == index ? dot : pal::DotOff);
}

void DrawArrow(Canvas &c, const Rect &r, bool left)
{
    c.Fill(r, { 245, 245, 245 });
    const int cy = r.y + r.h / 2, cx = r.x + r.w / 2;
    for (int i = 0; i < 6; ++i) {
        const int x = left ? cx - 3 + i : cx + 2 - i;
        c.VLine(x, cy - i, 2 * i + 1, { 20, 20, 24 });
    }
}

void DrawScroll(Canvas &c, const Rect &r, float from, float to)
{
    c.Box(r, { 83, 82, 92 });
    const int x0 = r.x + 2 + (int)(from * (r.w - 4)), x1 = r.x + 2 + (int)(to * (r.w - 4));
    c.Fill({ x0, r.y + 2, std::max(4, x1 - x0), r.h - 4 }, { 211, 210, 214 });
}

// ---- input ----
Input Input::Poll()
{
    static bool wasDown = false;
    Controller::Update();
    Input in;
    static const u32 keys[] = { Key::A, Key::B, Key::X, Key::Y, Key::L, Key::R, Key::Start, Key::Select,
                                Key::DPadUp, Key::DPadDown, Key::DPadLeft, Key::DPadRight };
    for (u32 k : keys) {
        if (Controller::IsKeyPressed(static_cast<Key>(k))) in.pressed |= k; // CTRPF 0.7.4 は Key 型
        if (Controller::IsKeyDown(static_cast<Key>(k))) in.held |= k;
    }
    const bool down = Touch::IsDown();
    if (down && !wasDown) {
        const UIntVector p = Touch::GetPosition();
        in.tap = true; in.tx = (int)p.x; in.ty = (int)p.y;
    }
    wasDown = down;
    return in;
}

int MoveFocus(const std::vector<Rect> &rs, int cur, int dx, int dy)
{
    if (cur < 0 || cur >= (int)rs.size()) return rs.empty() ? -1 : 0;
    const Rect &a = rs[cur];
    const int ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = cur; long bestScore = 0x7FFFFFFF;
    for (int i = 0; i < (int)rs.size(); ++i) {
        if (i == cur) continue;
        const Rect &b = rs[i];
        const int bx = b.x + b.w / 2, by = b.y + b.h / 2;
        int along, across;
        bool overlap;
        if (dx) {
            along = (bx - ax) * dx;
            overlap = std::min(a.B(), b.B()) - std::max(a.y, b.y) > 0;
            across = std::abs(by - ay);
        } else {
            along = (by - ay) * dy;
            overlap = std::min(a.R(), b.R()) - std::max(a.x, b.x) > 0;
            across = std::abs(bx - ax);
        }
        if (along <= 0) continue;
        // same row / column first; otherwise the nearest one that way
        const long score = overlap ? (long)along + across / 4 : 100000L + along + 3L * across;
        if (score < bestScore) { bestScore = score; best = i; }
    }
    return best;
}

bool UiMessage(const std::string &text, bool question)
{
    LoadingDone();
    Canvas c(320, 240);
    const Rect box{ 30, 60, 260, 120 };
    const Rect ok = question ? Rect{ 168, 146, 100, 22 } : Rect{ 110, 146, 100, 22 };
    const Rect no{ 52, 146, 100, 22 };
    int focus = question ? 0 : 1;        // 0 = いいえ, 1 = はい / OK
    Redraw rd;
    for (;;) {
        const Input in = Input::Poll();
        if (in.pressed & (Key::DPadLeft | Key::DPadRight)) { if (question) { focus ^= 1; rd.Mark(); } }
        if (in.pressed & Key::A) return question ? focus == 1 : true;
        if (in.pressed & Key::B) return false;
        if (in.tap) {
            if (ok.Hit(in.tx, in.ty)) return true;
            if (question && no.Hit(in.tx, in.ty)) return false;
        }
        if (rd.Need()) {
            c.Clear(pal::Black);
            c.Fill(box, pal::Bg);
            c.Box(box, pal::FrameGrey);
            c.Box(box.Inset(2), pal::FrameWhite);
            // up to 4 lines, split at '\n'
            int y = box.y + 12; size_t p = 0;
            while (p <= text.size() && y < box.y + 80) {
                size_t e = text.find('\n', p);
                if (e == std::string::npos) e = text.size();
                c.Text(box.x + 12, y, FitText(text.substr(p, e - p), box.w - 24), pal::Text);
                y += 18; p = e + 1;
            }
            DrawButton(c, ok, question ? "はい" : "OK");
            if (question) DrawButton(c, no, "いいえ");
            DrawFocus(c, focus == 1 ? ok : no);
            c.Present(OSD::GetBottomScreen());
            rd.Done();
        }
        EndFrame();
    }
}

} // namespace sw
