// メニューの描画で一番よく動く所の、速い版。できる絵は CTRPF 0.7.4 と 1 ドットも変わらない
// 元の関数は Makefile が「弱い」印に変えるので、ここにある物が使われる（一覧は Makefile の FASTDRAW）
#include <3ds.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "CTRPluginFrameworkImpl/Graphics/Font.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/PrivColor.hpp"
#include "CTRPluginFrameworkImpl/System/Screen.hpp"

#pragma GCC optimize("O2")

namespace CTRPluginFramework
{
    static u32 Pack(const Color &c, GSPGPU_FramebufferFormat f)
    {
        switch (f)
        {
            case GSP_RGB565_OES: return (c.r & 0xF8) << 8 | (c.g & 0xFC) << 3 | c.b >> 3;
            case GSP_RGB5_A1_OES: return (c.r & 0xF8) << 8 | (c.g & 0xF8) << 3 | (c.b >> 2 & 0x3E) | 1;
            case GSP_RGBA4_OES: return (c.r & 0xF0) << 8 | (c.g & 0xF0) << 4 | (c.b & 0xF0) | 15;
            default: return c.a | c.b << 8 | c.g << 16 | static_cast<u32>(c.r) << 24;
        }
    }

    // 画面の縦 1 列。Pack した色 x と y を交互に置く（最初が x）
    static void Column(u8 *dst, int n, u32 x, u32 y, GSPGPU_FramebufferFormat f)
    {
        if (f == GSP_BGR8_OES)
        {
            for (int i = 0; i < n; ++i, dst += 3) { const u32 c = i & 1 ? y : x; dst[0] = c >> 8; dst[1] = c >> 16; dst[2] = c >> 24; }
            return;
        }
        if (f == GSP_RGBA8_OES)
        {
            u32 *d = reinterpret_cast<u32 *>(dst);
            for (int i = 0; i < n; ++i) d[i] = i & 1 ? y : x;
            return;
        }
        u16 *d = reinterpret_cast<u16 *>(dst);
        if (n > 0 && reinterpret_cast<u32>(d) & 2) { *d++ = static_cast<u16>(x); std::swap(x, y); --n; }
        const u32 two = x | y << 16;               // 2 ドットずつ
        u32 *w = reinterpret_cast<u32 *>(d);
        for (; n >= 8; n -= 8, w += 4) { w[0] = two; w[1] = two; w[2] = two; w[3] = two; }
        for (; n >= 2; n -= 2) *w++ = two;
        if (n > 0) *reinterpret_cast<u16 *>(w) = static_cast<u16>(x);
    }

    void Renderer::DrawRect2(const IntRect &rect, const Color &color1, const Color &color2)
    {
        ScreenImpl *const scr = _rendererContext.screen;
        const int h = rect.size.y;
        u8 *dst = scr->GetLeftFrameBuffer(rect.leftTop.x, rect.leftTop.y + h - 1);
        const u32 stride = scr->GetStride();
        const GSPGPU_FramebufferFormat f = scr->GetFormat();
        u32 a = Pack(color2, f), b = Pack(color1, f);
        if ((h - 1) & 1) std::swap(a, b);
        for (int w = rect.size.x; w > 0; --w, dst += stride) Column(dst, h, a, b, f);
    }

    void Renderer::DrawLine(int x, int y, int length, const Color &color, int width)
    {
        if (y < 0) { width += y; y = 0; if (width < 0) return; }
        while (y + width > 240) { if (width <= 0) return; --width; }
        int end = y + width;
        if (PrivColor::_useClamp)
        {
            const IntRect &c = PrivColor::_clampArea;
            if (c.leftTop.y > y) { width -= c.leftTop.y - y; if (width <= 0) return; y = c.leftTop.y; }
            end = y + width;
            if (end > c.leftTop.y + c.size.y) { end = c.leftTop.y + c.size.y; width = end - y; }
            if (c.leftTop.x > x) { length -= c.leftTop.x - x; x = c.leftTop.x; }
            if (x + length > c.leftTop.x + c.size.x) length = c.leftTop.x + c.size.x - x;
        }
        if (width <= 0 || length <= 0) return;
        ScreenImpl *const scr = _rendererContext.screen;
        u8 *dst = scr->GetLeftFrameBuffer(x, end - 1);
        const u32 stride = scr->GetStride();
        const GSPGPU_FramebufferFormat f = scr->GetFormat();
        const u32 c = Pack(color, f);
        for (; length; --length, dst += stride) Column(dst, width, c, c, f);
    }

    // 字の 1 ドット。縁のぼかしは Color::Blend（Alpha）と同じ計算
    struct Ink
    {
        Color c;
        const bool direct = PrivColor::GetFormat() == GSP_RGB565_OES && !PrivColor::_useClamp;
        const u16 full = static_cast<u16>(Pack(c, GSP_RGB565_OES));
        const FCPointer from = PrivColor::FromFramebuffer;
        const F8Pointer to = PrivColor::ToFramebuffer;

        explicit Ink(const Color &color) : c(color) {}
        static u32 Mix(u32 bg, u32 fg, float k, float rest)
        {
            float v = static_cast<float>(bg) * rest;
            v += static_cast<float>(fg) * k;
            return std::min<u32>(static_cast<u32>(v), 255);
        }
        void Put(u8 *p, u32 a)
        {
            if (!direct) { c.a = static_cast<u8>(a); to(p, from(p).Blend(c, Color::BlendMode::Alpha)); return; }
            u16 *const d = reinterpret_cast<u16 *>(p);
            if (a == 255) { *d = full; return; }
            const float k = static_cast<float>(a) / 255.f, rest = 1.f - k;
            const u32 o = *d;
            *d = static_cast<u16>((Mix(o >> 8 & 0xF8, c.r, k, rest) & 0xF8) << 8 | (Mix(o >> 3 & 0xFC, c.g, k, rest) & 0xFC) << 3 | Mix(o << 3 & 0xF8, c.b, k, rest) >> 3);
        }
    };

    // 字は横 13 × 縦 16。flags: 1 = 太字、2 = 斜め
    int Renderer::DrawGlyph(ScreenImpl *screen, Glyph *glyph, int posX, int posY, Color color, u32 flags)
    {
        if (!screen || !glyph) return posY;
        const int x = static_cast<int>(static_cast<float>(posX) + glyph->xOffset);
        const u32 stride = screen->GetStride(), bpp = screen->GetBytesPerPixel();
        const u8 *src = glyph->glyph;
        u8 *row = screen->GetLeftFrameBuffer(x, posY);
        const bool bold = flags & 1, slant = flags & 2;
        u32 lean = slant ? 3 : 0;
        Ink ink(color);
        for (int y = 0; y < 16; ++y, row -= bpp)
        {
            if (y && slant && !((y - 1) & 3)) lean = (lean - 1) & 0xFF;
            u8 *p = row + stride * lean;
            for (int i = 0; i < 13; ++i, p += stride)
                if (const u32 a = *src++; a > 12) { ink.Put(p, a); if (bold) ink.Put(p + stride, a); }
        }
        return static_cast<int>(static_cast<float>(x) + glyph->xAdvance);
    }

    int Renderer::DrawGlyph(ScreenImpl *screen, Glyph *glyph, int posX, int posY, float &offset, Color color, u32 flags)
    {
        if (!screen || !glyph) return posY;
        int x = static_cast<int>(static_cast<float>(posX) + glyph->xOffset);
        const u32 stride = screen->GetStride(), bpp = screen->GetBytesPerPixel();
        u8 *row = screen->GetLeftFrameBuffer(x, posY), *p = row;
        const bool bold = flags & 1, slant = flags & 2;
        u32 lean = slant ? 3 : 0;
        int i = static_cast<int>(offset), y = 0, next = (i + 12) / 13 * 13;      // next = 次に行が変わる所
        if (!next) next = 13;
        Ink ink(color);
        for (; i < 208; ++i, p += stride)
        {
            if (i == next)
            {
                if (offset != 0.f) i = static_cast<int>(static_cast<float>(i) + offset);
                next = (i / 13 + 1) * 13;
                if (slant && !(y & 3)) lean = (lean - 1) & 0xFF;
                ++y;
                row -= bpp;
                p = row;
                if (i >= 208) break;
            }
            if (const u32 a = glyph->glyph[i]; a > 12) { ink.Put(p + stride * lean, a); if (bold) ink.Put(p + stride * (lean + 1), a); }
        }
        if (offset > 0.f) { x = static_cast<int>(static_cast<float>(x) - offset); offset = 0.f; }
        return static_cast<int>(static_cast<float>(x) + glyph->xAdvance);
    }
}

// 字の形の控え。元は 1 字ごとに小さい物を 3 つずつ取って一生残すので、大きい画面を開いている間に初めて出た字が、
// 大きな空きの真ん中に残って空きを割る。64 字分ずつまとめて取り、メニューを出している間に先に取っておく
namespace CTRPluginFramework
{
    u8 *GetOriginalGlyph(u32 glyphIndex);
    void ShrinkGlyph(u8 *dest, u8 *src);

    namespace
    {
        struct Kept { Glyph g; u32 index; Kept *next; u8 dots[0xE0]; };
        Kept *g_kept[256];                         // 番号の下 8 ビットごとの列
        Kept *g_spare;                             // まだ使っていない物
        u32   g_spares;

        bool MoreGlyphs(u32 n)
        {
            Kept *const k = static_cast<Kept *>(std::malloc(n * sizeof(Kept)));
            if (!k) return false;
            for (u32 i = 0; i < n; ++i) { k[i].next = g_spare; g_spare = &k[i]; }
            g_spares += n;
            return true;
        }
    }

    Glyph *Font::CacheGlyph(u32 glyphIndex)
    {
        const u32 row = glyphIndex & 255;
        for (Kept *k = g_kept[row]; k; k = k->next) if (k->index == glyphIndex) return &k->g;
        _mutex.Lock();
        Kept *k = g_kept[row];
        while (k && k->index != glyphIndex) k = k->next;      // 待っている間に、別のスレッドが控えた
        if (!k && (g_spare || MoreGlyphs(64) || MoreGlyphs(1)))
        {
            k = g_spare;
            g_spare = k->next;
            --g_spares;
            std::memset(k->dots, 0, sizeof k->dots);
            ShrinkGlyph(k->dots, GetOriginalGlyph(glyphIndex));
            fontGlyphPos_s pos;
            charWidthInfo_s *width;
            Renderer::FontCalcGlyphPos(&pos, &width, static_cast<int>(glyphIndex), 0.5f, 0.5f);
            k->g.xOffset = glyphIndex ? roundf(pos.xOffset) : 0.f;
            k->g.xAdvance = floorf(glyphIndex ? pos.xAdvance - pos.xOffset : pos.xAdvance);
            k->g.glyph = k->dots;
            k->index = glyphIndex;
            k->next = g_kept[row];
            __dmb();                               // 中身を書き終えてから、見えるようにする
            g_kept[row] = k;
        }
        _mutex.Unlock();
        return k ? &k->g : nullptr;                // 空きが無ければ、そこで字を終わりにする
    }

    // メニューを出している間（大きい画面が無い時）に毎フレーム呼ぶ。次の画面で初めて出る字の分
    void Font::KeepRoom(void)
    {
        if (g_spares >= 128) return;
        _mutex.Lock();
        MoreGlyphs(64);
        _mutex.Unlock();
    }
}

// 字の番号。元は字の表を前から順に探すので、一度探した字は覚えておく（1 つ = 字 << 16 | 番号。1 回で書くので、2 つのスレッドから使える）
extern "C" int __real_fontGlyphIndexFromCodePoint(CFNT_s *font, u32 code);
extern "C" int __wrap_fontGlyphIndexFromCodePoint(CFNT_s *font, u32 code)
{
    static u32 seen[512];
    if (font || !code || code > 0xFFFF) return __real_fontGlyphIndexFromCodePoint(font, code);
    u32 &s = seen[(code ^ code >> 9) & 511];
    const u32 was = s;
    if (was >> 16 == code) return static_cast<int>(was & 0xFFFF);
    const int i = __real_fontGlyphIndexFromCodePoint(font, code);
    if (i >= 0 && i < 0xFFFF) s = code << 16 | static_cast<u32>(i);
    return i;
}
