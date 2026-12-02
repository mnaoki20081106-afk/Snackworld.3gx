// C++20 / CalcEngine.hpp / CTRPF 3gx / Snack World — プログラマー電卓の計算部分（画面なし、ホストでも試せる）
//
// 動きは Windows の電卓「プログラマー」に合わせる:
//  ・数字を打つ → 二項演算子を押すと式に積む → = で優先順位つきで計算
//  ・優先順位: × ÷ % > + − > << >> > AND NAND > XOR > OR NOR
//  ・NOT と ± は今の値にすぐ効く
//  ・語長 (QWORD/DWORD/WORD/BYTE) で値を切り詰め、DEC は符号つきで表示
//  ・>> は シフトの種類（算術 / 論理 / 循環）に従う。<< は循環のときだけ回転
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace calc {

enum class Op : uint8_t { None, Add, Sub, Mul, Div, Mod, Shl, Shr, And, Or, Xor, Nand, Nor, LParen, RParen };
enum class Shift : uint8_t { Arith, Logical, Rotate };

inline const char *OpText(Op o) {
    switch (o) {
    case Op::Add: return "+"; case Op::Sub: return "-"; case Op::Mul: return "*"; case Op::Div: return "/";
    case Op::Mod: return "%"; case Op::Shl: return "<<"; case Op::Shr: return ">>"; case Op::And: return "AND";
    case Op::Or: return "OR"; case Op::Xor: return "XOR"; case Op::Nand: return "NAND"; case Op::Nor: return "NOR";
    case Op::LParen: return "("; case Op::RParen: return ")"; default: return "";
    }
}

struct Engine {
    int bits = 32;              // 64 / 32 / 16 / 8
    int base = 16;              // 16 / 10 / 8 / 2
    Shift shift = Shift::Arith;
    uint64_t value = 0;         // 今の値（語長で切り詰め済み）
    bool typing = false;        // 数字を打っている途中
    bool justEvaluated = false; // = の直後
    std::string error;          // 0 で割った等
    struct Tok { bool isNum; uint64_t v; Op op; };
    std::vector<Tok> expr;      // = を押すまでの式
    int open = 0;               // 閉じていない (

    uint64_t Mask() const { return bits >= 64 ? ~0ull : ((1ull << bits) - 1); }
    int64_t Signed(uint64_t v) const {
        v &= Mask();
        if (bits < 64 && (v >> (bits - 1)) & 1) return (int64_t)(v | ~Mask());
        return (int64_t)v;
    }
    int MaxDigits() const {
        switch (base) { case 16: return bits / 4; case 2: return bits; case 8: return (bits + 2) / 3; default: return bits == 64 ? 19 : bits == 32 ? 10 : bits == 16 ? 5 : 3; }
    }

    // ---- 表示 ----
    std::string Format(uint64_t v, int b) const {
        v &= Mask();
        if (b == 10) return std::to_string(Signed(v));
        if (v == 0) return "0";
        std::string s;
        const char *dg = "0123456789ABCDEF";
        while (v) { s.insert(s.begin(), dg[v % b]); v /= b; }
        return s;
    }
    std::string ExprText() const {
        std::string s;
        for (const Tok &t : expr) {
            if (!s.empty()) s += ' ';
            s += t.isNum ? Format(t.v, base) : OpText(t.op);
        }
        return s;
    }

    // ---- 入力 ----
    void ClearAll() { value = 0; typing = false; justEvaluated = false; expr.clear(); open = 0; error.clear(); }
    bool DigitOk(int d) const { return d >= 0 && d < base; }
    void Digit(int d) {
        if (!error.empty()) ClearAll();
        if (!DigitOk(d)) return;
        if (justEvaluated) { expr.clear(); open = 0; justEvaluated = false; }
        if (!typing) { value = 0; typing = true; }
        // 桁数の上限（DEC は値が語長に収まるか）
        if (base == 10) {
            const int64_t cur = Signed(value);
            const bool neg = cur < 0;
            const uint64_t mag = neg ? (uint64_t)(-(cur + 1)) + 1 : (uint64_t)cur;
            const uint64_t limit = bits >= 64 ? 0x7FFFFFFFFFFFFFFFull : (1ull << (bits - 1)) - 1;
            if (mag > (limit - d) / 10) return;
            const uint64_t nm = mag * 10 + d;
            value = (neg ? (0 - nm) : nm) & Mask();
        } else {
            if ((int)Format(value, base).size() >= MaxDigits() && value != 0) return;
            value = (value * base + d) & Mask();
        }
    }
    void Backspace() {
        if (!error.empty()) { ClearAll(); return; }
        if (!typing) return;
        if (base == 10) value = (uint64_t)(Signed(value) / 10) & Mask();
        else value = (value / base) & Mask();
    }
    void Negate() {
        if (!error.empty()) return;
        value = (0 - value) & Mask();
        if (justEvaluated) { expr.clear(); justEvaluated = false; }
    }
    void Not() {
        if (!error.empty()) return;
        value = (~value) & Mask();
        if (justEvaluated) { expr.clear(); justEvaluated = false; }
    }
    void Binary(Op o) {
        if (!error.empty()) return;
        if (justEvaluated) { expr.clear(); open = 0; justEvaluated = false; }
        const bool lastIsOp = !expr.empty() && !expr.back().isNum && expr.back().op != Op::LParen && expr.back().op != Op::RParen;
        const bool lastIsClose = !expr.empty() && !expr.back().isNum && expr.back().op == Op::RParen;
        if (lastIsOp && !typing) { expr.back().op = o; return; }   // 演算子の押し直し
        if (!lastIsClose) expr.push_back({true, value, Op::None});
        expr.push_back({false, 0, o});
        typing = false;
    }
    void LParen() {
        if (!error.empty()) return;
        if (justEvaluated) { expr.clear(); open = 0; justEvaluated = false; }
        if (!expr.empty() && (expr.back().isNum || expr.back().op == Op::RParen)) return;   // 数字の直後は不可
        expr.push_back({false, 0, Op::LParen});
        ++open;
        typing = false;
        value = 0;
    }
    void RParen() {
        if (!error.empty() || open == 0) return;
        if (expr.empty() || expr.back().op != Op::RParen) expr.push_back({true, value, Op::None});
        expr.push_back({false, 0, Op::RParen});
        --open;
        typing = false;
        // 括弧の中を計算して今の値に出す
        uint64_t v;
        std::vector<Tok> inner;
        int depth = 0;
        size_t i = expr.size() - 1;
        for (; i-- > 0;) {
            if (!expr[i].isNum && expr[i].op == Op::RParen) ++depth;
            if (!expr[i].isNum && expr[i].op == Op::LParen) { if (depth == 0) break; --depth; }
        }
        inner.assign(expr.begin() + i + 1, expr.end() - 1);
        if (Eval(inner, v)) value = v;
    }
    void Equals() {
        if (!error.empty()) { ClearAll(); return; }
        if (expr.empty()) { typing = false; justEvaluated = true; return; }
        if (expr.back().isNum == false && expr.back().op != Op::RParen) expr.push_back({true, value, Op::None});
        while (open > 0) { expr.push_back({false, 0, Op::RParen}); --open; }
        uint64_t v;
        if (Eval(expr, v)) value = v;
        typing = false;
        justEvaluated = true;
    }
    void SetBits(int b) { bits = b; value &= Mask(); for (Tok &t : expr) t.v &= Mask(); }

    // ---- 計算 ----
    static int Prec(Op o) {
        switch (o) {
        case Op::Mul: case Op::Div: case Op::Mod: return 6;
        case Op::Add: case Op::Sub: return 5;
        case Op::Shl: case Op::Shr: return 4;
        case Op::And: case Op::Nand: return 3;
        case Op::Xor: return 2;
        case Op::Or: case Op::Nor: return 1;
        default: return 0;
        }
    }
    bool Apply(Op o, uint64_t a, uint64_t b, uint64_t &out) {
        const uint64_t m = Mask();
        a &= m; b &= m;
        switch (o) {
        case Op::Add: out = a + b; break;
        case Op::Sub: out = a - b; break;
        case Op::Mul: out = (uint64_t)(Signed(a) * Signed(b)); break;
        case Op::Div:
            if (b == 0) { error = "Cannot divide by zero"; return false; }
            out = (uint64_t)(Signed(a) / Signed(b)); break;
        case Op::Mod:
            if (b == 0) { error = "Cannot divide by zero"; return false; }
            out = (uint64_t)(Signed(a) % Signed(b)); break;
        case Op::And: out = a & b; break;
        case Op::Or: out = a | b; break;
        case Op::Xor: out = a ^ b; break;
        case Op::Nand: out = ~(a & b); break;
        case Op::Nor: out = ~(a | b); break;
        case Op::Shl: {
            const uint64_t n = b % (uint64_t)bits;
            if (shift == Shift::Rotate) out = n ? ((a << n) | (a >> (bits - n))) : a;
            else out = b >= (uint64_t)bits ? 0 : a << b;
            break;
        }
        case Op::Shr: {
            if (shift == Shift::Rotate) { const uint64_t n = b % (uint64_t)bits; out = n ? ((a >> n) | (a << (bits - n))) : a; }
            else if (shift == Shift::Logical) out = b >= (uint64_t)bits ? 0 : a >> b;
            else { const int64_t s = Signed(a); out = (uint64_t)(b >= (uint64_t)bits ? (s < 0 ? -1 : 0) : (s >> b)); }
            break;
        }
        default: out = b; break;
        }
        out &= m;
        return true;
    }
    // 優先順位つきで計算（操車場）
    bool Eval(const std::vector<Tok> &toks, uint64_t &out) {
        std::vector<uint64_t> vals;
        std::vector<Op> ops;
        auto reduce = [&]() -> bool {
            if (vals.size() < 2 || ops.empty()) return false;
            const uint64_t b = vals.back(); vals.pop_back();
            const uint64_t a = vals.back(); vals.pop_back();
            uint64_t r;
            if (!Apply(ops.back(), a, b, r)) return false;
            ops.pop_back();
            vals.push_back(r);
            return true;
        };
        for (const Tok &t : toks) {
            if (t.isNum) { vals.push_back(t.v & Mask()); continue; }
            if (t.op == Op::LParen) { ops.push_back(Op::LParen); continue; }
            if (t.op == Op::RParen) {
                while (!ops.empty() && ops.back() != Op::LParen) if (!reduce()) return false;
                if (!ops.empty()) ops.pop_back();
                continue;
            }
            while (!ops.empty() && ops.back() != Op::LParen && Prec(ops.back()) >= Prec(t.op)) if (!reduce()) return false;
            ops.push_back(t.op);
        }
        while (!ops.empty()) { if (ops.back() == Op::LParen) { ops.pop_back(); continue; } if (!reduce()) return false; }
        if (vals.empty()) return false;
        out = vals.back() & Mask();
        return true;
    }
};

} // namespace calc
