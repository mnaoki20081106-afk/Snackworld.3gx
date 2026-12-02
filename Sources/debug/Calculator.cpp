// C++20 / Calculator.cpp / CTRPF 3gx / Snack World — プログラマー電卓の画面
//
// 見た目は配布されていた電卓（写真 2026-12-02）に寄せる:
//  下画面: [HEX][DEC][OCT][BIN][語長][×] / [ビット単位▼][ビットシフト▼] / 5×6 のキー
//  上画面: Calculator・語長とシフトの種類・式・大きい数字・HEX/DEC/OCT/BIN・操作の説明
// 操作: タッチ / 十字キー＋A、L R: 進数、SELECT: 語長、X: BS、Y: C、START: =、B: 閉じる
#include "DebugTools.hpp"
#include "CalcEngine.hpp"
#include "Ui.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Window.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace dbg {
using namespace CTRPluginFramework;

namespace {

// ---- 色（写真から） ----
const Color kBg(16, 16, 20);
const Color kKeyNum(92, 98, 114);      // 数字キー（明るめ）
const Color kKeyOp(52, 56, 70);        // 演算子キー
const Color kKeyEdge(30, 30, 36);
const Color kKeyText(240, 240, 240);
const Color kKeyDim(110, 112, 122);    // 使えないキーの文字
const Color kBlue(18, 108, 214);       // = と選択中の進数
const Color kFocus(250, 250, 250);
const Color kTab(60, 62, 76);
const Color kTabText(220, 220, 226);
const Color kRed(221, 46, 68);   // 🟥
const Color kTopText(235, 235, 235);
const Color kTopDim(170, 170, 176);

// ---- 大きい数字（5×7 を拡大） ----
const char *Glyph5x7(char c) {
    switch (c) {
    case '0': return "01110100011001110101110011000101110"; case '1': return "00100011000010000100001000010001110";
    case '2': return "01110100010000100010001000100011111"; case '3': return "11111000100010000010000011000101110";
    case '4': return "00010001100101010010111110001000010"; case '5': return "11111100001111000001000011000101110";
    case '6': return "00110010001000011110100011000101110"; case '7': return "11111000010001000100010000100001000";
    case '8': return "01110100011000101110100011000101110"; case '9': return "01110100011000101111000010001001100";
    case 'A': return "01110100011000111111100011000110001"; case 'B': return "11110100011000111110100011000111110";
    case 'C': return "01110100011000010000100001000101110"; case 'D': return "11100100101000110001100011001011100";
    case 'E': return "11111100001000011110100001000011111"; case 'F': return "11111100001000011110100001000010000";
    case '-': return "00000000000000011111000000000000000";
    default:  return "00000000000000000000000000000000000";
    }
}
int BigWidth(const std::string &s, int k) { return (int)s.size() * 6 * k - k; }
void DrawBig(const std::string &s, int right, int y, int k, const Color &c) {
    int x = right - BigWidth(s, k);
    for (char ch : s) {
        const char *g = Glyph5x7(ch);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (g[row * 5 + col] == '1') Renderer::DrawRect(x + col * k, y + row * k, k, k, c, true);
        x += 6 * k;
    }
}

void Text(const std::string &s, int x, int y, const Color &c, int maxX = 380) {
    int yy = y;
    Renderer::DrawSysString(s.c_str(), x, yy, maxX, c);
}
void TextC(const std::string &s, const sw::Rect &r, const Color &c) {
    const int w = (int)Renderer::GetTextSize(s.c_str());
    Text(s, r.x + (r.w - w) / 2, r.y + (r.h - 16) / 2, c, r.R());
}

// ---- キー ----
enum class K { D0, D1, D2, D3, D4, D5, D6, D7, D8, D9, DA, DB, DC, DD, DE, DF,
               Shl, Shr, Clear, Bs, LPar, RPar, Mod, Div, Mul, Sub, Add, Neg, Dot, Eq,
               Hex, Dec, Oct, Bin, Size, Close, BitMenu, ShiftMenu };

struct CalcKey { K k; sw::Rect r; const char *label; };

std::vector<CalcKey> Layout() {
    std::vector<CalcKey> v;
    // 1 段目: 進数・語長・閉じる
    v.push_back({K::Hex,  {24, 24, 44, 18}, "HEX"});
    v.push_back({K::Dec,  {70, 24, 44, 18}, "DEC"});
    v.push_back({K::Oct,  {116, 24, 44, 18}, "OCT"});
    v.push_back({K::Bin,  {162, 24, 44, 18}, "BIN"});
    v.push_back({K::Size, {208, 24, 64, 18}, ""});
    v.push_back({K::Close,{276, 24, 20, 18}, ""});
    // 2 段目
    v.push_back({K::BitMenu,   {24, 45, 134, 18}, "ビット単位 ▼"});
    v.push_back({K::ShiftMenu, {162, 45, 134, 18}, "ビットシフト ▼"});
    // 5×6 のキー
    static const K grid[6][5] = {
        {K::DA, K::Shl, K::Shr, K::Clear, K::Bs},
        {K::DB, K::LPar, K::RPar, K::Mod, K::Div},
        {K::DC, K::D7, K::D8, K::D9, K::Mul},
        {K::DD, K::D4, K::D5, K::D6, K::Sub},
        {K::DE, K::D1, K::D2, K::D3, K::Add},
        {K::DF, K::Neg, K::D0, K::Dot, K::Eq},
    };
    static const char *labels[6][5] = {
        {"A", "<<", ">>", "C", "BS"},
        {"B", "(", ")", "%", "\xC3\xB7"},
        {"C", "7", "8", "9", "\xC3\x97"},
        {"D", "4", "5", "6", "-"},
        {"E", "1", "2", "3", "+"},
        {"F", "\xC2\xB1", "0", ".", "="},
    };
    for (int r = 0; r < 6; ++r)
        for (int c = 0; c < 5; ++c)
            v.push_back({grid[r][c], {24 + c * 55, 66 + r * 25, 53, 23}, labels[r][c]});
    return v;
}

int DigitOf(K k) { return (int)k <= (int)K::DF ? (int)k : -1; }
bool IsNumKey(K k) { return DigitOf(k) >= 0; }
const char *SizeName(int bits) { return bits == 64 ? "QWORD" : bits == 32 ? "DWORD" : bits == 16 ? "WORD" : "BYTE"; }
const char *ShiftName(calc::Shift s) { return s == calc::Shift::Arith ? "算術シフト" : s == calc::Shift::Logical ? "論理シフト" : "循環シフト"; }

bool Enabled(const calc::Engine &e, K k) {
    const int d = DigitOf(k);
    if (d >= 0) return e.DigitOk(d);
    if (k == K::Dot) return false;   // 整数だけ
    return true;
}

// ---- 下画面のポップアップ ----
// ビット単位: AND OR NOT / NAND NOR XOR（写真の 3×2）
int RunBitPopup() {
    static const char *names[6] = {"AND", "OR", "NOT", "NAND", "NOR", "XOR"};
    sw::Rect cells[6];
    for (int i = 0; i < 6; ++i) cells[i] = {30 + (i % 3) * 52, 66 + (i / 3) * 40, 50, 38};
    int focus = 0;
    for (;;) {
        sw::Input in = sw::Input::Poll();
        if (in.pressed & (u32)Key::B) return -1;
        if (in.pressed & (u32)Key::DPadRight) focus = focus % 3 < 2 ? focus + 1 : focus;
        if (in.pressed & (u32)Key::DPadLeft) focus = focus % 3 > 0 ? focus - 1 : focus;
        if (in.pressed & (u32)Key::DPadDown) focus = focus < 3 ? focus + 3 : focus;
        if (in.pressed & (u32)Key::DPadUp) focus = focus >= 3 ? focus - 3 : focus;
        if (in.pressed & (u32)Key::A) return focus;
        if (in.tap) {
            for (int i = 0; i < 6; ++i) if (cells[i].Hit(in.tx, in.ty)) return i;
            if (!sw::Rect{26, 62, 162, 86}.Hit(in.tx, in.ty)) return -1;
        }
        Renderer::SetTarget(BOTTOM);
        Renderer::DrawRect(26, 62, 162, 86, kBg, true);
        Renderer::DrawRect(26, 62, 162, 86, kFocus, false);
        for (int i = 0; i < 6; ++i) {
            Renderer::DrawRect(cells[i].x, cells[i].y, cells[i].w, cells[i].h, kKeyOp, true);
            TextC(names[i], cells[i], kKeyText);
            if (i == focus) Renderer::DrawRect(cells[i].x, cells[i].y, cells[i].w, cells[i].h, kFocus, false, 2);
        }
        Renderer::EndFrame();
    }
}

// ビットシフト: ● 算術 / ○ 論理 / ○ 循環
int RunShiftPopup(calc::Shift cur) {
    sw::Rect rows[3];
    for (int i = 0; i < 3; ++i) rows[i] = {164, 66 + i * 26, 130, 24};
    int focus = (int)cur;
    for (;;) {
        sw::Input in = sw::Input::Poll();
        if (in.pressed & (u32)Key::B) return -1;
        if (in.pressed & (u32)Key::DPadDown) focus = std::min(2, focus + 1);
        if (in.pressed & (u32)Key::DPadUp) focus = std::max(0, focus - 1);
        if (in.pressed & (u32)Key::A) return focus;
        if (in.tap) {
            for (int i = 0; i < 3; ++i) if (rows[i].Hit(in.tx, in.ty)) return i;
            if (!sw::Rect{160, 62, 138, 84}.Hit(in.tx, in.ty)) return -1;
        }
        Renderer::SetTarget(BOTTOM);
        Renderer::DrawRect(160, 62, 138, 84, kBg, true);
        Renderer::DrawRect(160, 62, 138, 84, kFocus, false);
        static const char *names[3] = {"算術シフト", "論理シフト", "循環シフト"};
        for (int i = 0; i < 3; ++i) {
            Renderer::DrawRect(rows[i].x, rows[i].y, rows[i].w, rows[i].h, kKeyOp, true);
            Text(std::string(i == (int)cur ? "\xE2\x97\x8F " : "\xE2\x97\x8B ") + names[i], rows[i].x + 8, rows[i].y + 4, kKeyText, rows[i].R());
            if (i == focus) Renderer::DrawRect(rows[i].x, rows[i].y, rows[i].w, rows[i].h, kFocus, false, 2);
        }
        Renderer::EndFrame();
    }
}

// ---- 上画面 ----
void RenderTop(const calc::Engine &e) {
    Renderer::SetTarget(TOP);
    Window::TopWindow.Draw();
    const int x0 = 35, y0 = 25, right = 365;
    Text("Calculator", x0, y0, kTopText);
    Renderer::DrawLine(x0, y0 + 17, 110, kTopText);
    Text(std::string(SizeName(e.bits)) + "  " + ShiftName(e.shift), 200, y0, kTopDim);

    // 式（長いときは右側だけ）
    std::string ex = e.ExprText();
    while (!ex.empty() && Renderer::GetTextSize(ex.c_str()) > right - x0) ex.erase(0, 1);
    if (!ex.empty()) Text(ex, right - (int)Renderer::GetTextSize(ex.c_str()), y0 + 24, kTopDim);

    // 大きい数字（入りきらなければ小さく）
    if (!e.error.empty()) {
        Text(e.error, right - (int)Renderer::GetTextSize(e.error.c_str()), y0 + 50, kRed);
    } else {
        std::string big = e.Format(e.value, e.base);
        int k = 3;
        while (k > 1 && BigWidth(big, k) > right - x0) --k;
        if (BigWidth(big, k) > right - x0) big = big.substr(big.size() - (right - x0) / 6);
        DrawBig(big, right, y0 + 46, k, kTopText);
    }

    // HEX / DEC / OCT / BIN（選択中に青い棒）
    static const int bases[4] = {16, 10, 8, 2};
    static const char *names[4] = {"HEX", "DEC", "OCT", "BIN"};
    int y = 100;
    for (int i = 0; i < 4; ++i) {
        if (e.base == bases[i]) Renderer::DrawRect(x0, y + 2, 3, 12, kBlue, true);
        Text(names[i], x0 + 8, y, kTopText);
        std::string v = e.Format(e.value, bases[i]);
        if (bases[i] == 2) {
            // 4 桁ずつ区切り、長ければ 2 行
            std::string g;
            for (size_t j = 0; j < v.size(); ++j) { if (j && (v.size() - j) % 4 == 0) g += ' '; g += v[j]; }
            const int maxW = right - (x0 + 44);
            if (Renderer::GetTextSize(g.c_str()) > maxW) {
                const size_t cut = g.size() / 2 + (g.size() / 2) % 5;   // 区切りの位置で 2 行に
                Text(g.substr(0, cut), x0 + 44, y, kTopText, right);
                y += 14;
                Text(g.substr(cut), x0 + 44, y, kTopText, right);
            } else Text(g, x0 + 44, y, kTopText, right);
        } else {
            Text(v, x0 + 44, y, kTopText, right);
        }
        y += 16;
    }
    Text("L R:進数  SELECT:桁数  X:BS  Y:C  START:=", x0, 198, kTopDim, right);
}

// ---- 下画面 ----
void RenderBottom(const calc::Engine &e, const std::vector<CalcKey> &keys, int focus) {
    Renderer::SetTarget(BOTTOM);
    Window::BottomWindow.Draw();
    Renderer::DrawRect(22, 22, 276, 196, kBg, true);
    for (int i = 0; i < (int)keys.size(); ++i) {
        const CalcKey &k = keys[i];
        const sw::Rect &r = k.r;
        std::string label = k.label;
        Color fill = IsNumKey(k.k) || k.k == K::Neg || k.k == K::Dot ? kKeyNum : kKeyOp;
        Color text = Enabled(e, k.k) ? kKeyText : kKeyDim;
        switch (k.k) {
        case K::Eq: fill = kBlue; break;
        case K::Hex: case K::Dec: case K::Oct: case K::Bin: {
            fill = kTab;
            const int b = k.k == K::Hex ? 16 : k.k == K::Dec ? 10 : k.k == K::Oct ? 8 : 2;
            if (e.base == b) Renderer::DrawRect(r.x + 4, r.B() - 3, r.w - 8, 2, kBlue, true);
            break;
        }
        case K::Size: fill = kTab; label = SizeName(e.bits); break;
        case K::BitMenu: case K::ShiftMenu: fill = kTab; break;
        case K::Close:
            Renderer::DrawRect(r.x, r.y, r.w, r.h, kRed, false);
            Renderer::DrawLine(IntVector(r.x + 5, r.y + 4), IntVector(r.R() - 6, r.B() - 5), kRed);
            Renderer::DrawLine(IntVector(r.R() - 6, r.y + 4), IntVector(r.x + 5, r.B() - 5), kRed);
            if (i == focus) Renderer::DrawRect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, kFocus, false, 2);
            continue;
        default: break;
        }
        Renderer::DrawRect(r.x, r.y, r.w, r.h, fill, true);
        Renderer::DrawRect(r.x, r.y, r.w, r.h, kKeyEdge, false);
        TextC(label, r, k.k == K::Hex || k.k == K::Dec || k.k == K::Oct || k.k == K::Bin || k.k == K::Size ||
                        k.k == K::BitMenu || k.k == K::ShiftMenu ? kTabText : text);
        if (i == focus) Renderer::DrawRect(r.x, r.y, r.w, r.h, kFocus, false, 2);
    }
}

// キーを押した
bool Press(calc::Engine &e, K k) {   // false = 閉じる
    const int d = DigitOf(k);
    if (d >= 0) { e.Digit(d); return true; }
    switch (k) {
    case K::Shl: e.Binary(calc::Op::Shl); break;
    case K::Shr: e.Binary(calc::Op::Shr); break;
    case K::Clear: e.ClearAll(); break;
    case K::Bs: e.Backspace(); break;
    case K::LPar: e.LParen(); break;
    case K::RPar: e.RParen(); break;
    case K::Mod: e.Binary(calc::Op::Mod); break;
    case K::Div: e.Binary(calc::Op::Div); break;
    case K::Mul: e.Binary(calc::Op::Mul); break;
    case K::Sub: e.Binary(calc::Op::Sub); break;
    case K::Add: e.Binary(calc::Op::Add); break;
    case K::Neg: e.Negate(); break;
    case K::Eq: e.Equals(); break;
    case K::Hex: e.base = 16; break;
    case K::Dec: e.base = 10; break;
    case K::Oct: e.base = 8; break;
    case K::Bin: e.base = 2; break;
    case K::Size: e.SetBits(e.bits == 64 ? 32 : e.bits == 32 ? 16 : e.bits == 16 ? 8 : 64); break;
    case K::Close: return false;
    case K::BitMenu: {
        const int r = RunBitPopup();
        static const calc::Op ops[6] = {calc::Op::And, calc::Op::Or, calc::Op::None, calc::Op::Nand, calc::Op::Nor, calc::Op::Xor};
        if (r == 2) e.Not();
        else if (r >= 0) e.Binary(ops[r]);
        break;
    }
    case K::ShiftMenu: {
        const int r = RunShiftPopup(e.shift);
        if (r >= 0) e.shift = (calc::Shift)r;
        break;
    }
    default: break;
    }
    return true;
}

calc::Engine sEngine;   // 閉じても値は残す（メニューを開き直したとき続きから）

} // namespace

void CalculatorMenu(MenuEntry *) {
    calc::Engine &e = sEngine;
    const std::vector<CalcKey> keys = Layout();
    std::vector<sw::Rect> rects;
    for (const CalcKey &k : keys) rects.push_back(k.r);
    int focus = (int)keys.size() - 1;   // =
    for (;;) {
        sw::Input in = sw::Input::Poll();
        if (in.pressed & (u32)Key::B) break;
        if (in.pressed & (u32)Key::L) e.base = e.base == 16 ? 2 : e.base == 10 ? 16 : e.base == 8 ? 10 : 8;
        if (in.pressed & (u32)Key::R) e.base = e.base == 16 ? 10 : e.base == 10 ? 8 : e.base == 8 ? 2 : 16;
        if (in.pressed & (u32)Key::Select) Press(e, K::Size);
        if (in.pressed & (u32)Key::X) e.Backspace();
        if (in.pressed & (u32)Key::Y) e.ClearAll();
        if (in.pressed & (u32)Key::Start) e.Equals();
        if (in.pressed & (u32)Key::DPadUp) focus = sw::MoveFocus(rects, focus, 0, -1);
        if (in.pressed & (u32)Key::DPadDown) focus = sw::MoveFocus(rects, focus, 0, 1);
        if (in.pressed & (u32)Key::DPadLeft) focus = sw::MoveFocus(rects, focus, -1, 0);
        if (in.pressed & (u32)Key::DPadRight) focus = sw::MoveFocus(rects, focus, 1, 0);
        if ((in.pressed & (u32)Key::A) && Enabled(e, keys[focus].k) && !Press(e, keys[focus].k)) break;
        if (in.tap) {
            bool close = false;
            for (int i = 0; i < (int)keys.size(); ++i)
                if (keys[i].r.Hit(in.tx, in.ty)) {
                    focus = i;
                    if (Enabled(e, keys[i].k) && !Press(e, keys[i].k)) close = true;
                    break;
                }
            if (close) break;
        }
        RenderTop(e);
        RenderBottom(e, keys, focus);
        Renderer::EndFrame();
    }
}

} // namespace dbg
