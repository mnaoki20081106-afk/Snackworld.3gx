// C++20 / Breakpoints.cpp / CTRPF 3gx / Snack World — ブレークポイント管理
//
// CPU のブレークポイントではなく、置いた場所の 1 命令を「b 中継」に書き換える。
//   中継（ゲームのコード内の空き 0x792BA0〜 / 0x792FC0〜、8 バイトずつ）: ldr pc,[pc,#-4] / スタブのアドレス
//   スタブ（プラグインのメモリ）: レジスタを保存して BpCommon → BpOnHit、戻ったら元の 1 命令を実行して address+4 へ
// 書き換えるのは 1 命令だけなので、次の命令へ別の場所から飛んできても問題ない。
//  ・4 バイト境界だけ（Thumb は不可）
//  ・元の命令が分岐 / PC 相対だと置けない（別の場所で実行するため）
// 当たったら、そのスレッドを止めて上画面にレジスタ・スタックを出す（画面は専用スレッド、下の説明を参照）。
//  A: レジスタの操作（値の変更 / Hex Editor）  X: BP の操作（有効・無効 / 削除）  B: 閉じて続行
#include "DebugTools.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/OSDImpl.hpp"
#include "CTRPluginFrameworkImpl/System/ProcessImpl.hpp"
#include "CTRPluginFrameworkImpl/System/Screen.hpp"
#include "CTRPluginFrameworkImpl/System/Services/Gsp.hpp"
#include "csvc.h"
#include <3ds.h>
#include <algorithm>
#include <cstring>
#include <functional>
#include <new>
#include <string>
#include <vector>

extern "C" {
void BpCommon(void);
void BpOnHit(u32 *regs, u32 index, u32 *cpsr);
}

namespace dbg {
using namespace CTRPluginFramework;

namespace {

constexpr int kMax = 16;

// 色: 緑は 🟩 くらいの濃さ（白い選択の上でも読める）。選択中の行は黄色
const Color kOrange(255, 170, 60);
const Color kSel(255, 235, 40);
const Color kDim(200, 200, 200);
const Color kGood(120, 177, 89);    // 🟩 #78B159
const Color kBad(221, 46, 68);     // 🟥 #DD2E44
const Color kOff(140, 140, 140);

constexpr int kStubWords = 11;
// 中継の置き場所（ゲームの .text の末尾の空き。どちらもほかのケーブの後ろ: 0x792B00+0xA0 / 0x792F00+0xC0）
constexpr u32 kTrampolines[kMax] = {
    0x792BA0, 0x792BA8, 0x792BB0, 0x792BB8, 0x792BC0, 0x792BC8, 0x792BD0, 0x792BD8,
    0x792BE0, 0x792BE8, 0x792BF0, 0x792BF8, 0x792FC0, 0x792FC8, 0x792FD0, 0x792FD8,
};

struct Bp {
    bool used = false;
    bool enabled = false;
    bool freeAfterHit = false;   // 止まっている間に削除された（スタブを実行中なので、戻ってから空ける）
    u32 addr = 0;
    u32 orig = 0;
    u32 hits = 0;
};

Bp sBps[kMax];
u32 sStubs[kMax][kStubWords] __attribute__((aligned(32)));   // プラグインのメモリ（CTRPF の Hook と同じく実行できる）
LightLock sHitLock;
bool sLockInit = false;

void FlushCode(u32 addr, u32 size) {
    svcFlushProcessDataCache(CUR_PROCESS_HANDLE, addr, size);
    svcInvalidateEntireInstructionCache();
}

// ---- 別の場所で実行してよい命令か（PC を読む命令・分岐は不可） ----
bool Relocatable(u32 ins) {
    const u32 cond = ins >> 28;
    if (cond == 0xF) return false;                         // BLX imm・PLD など（念のため全部不可）
    const u32 op = (ins >> 25) & 7;
    const u32 rn = (ins >> 16) & 0xF, rd = (ins >> 12) & 0xF, rm = ins & 0xF;
    switch (op) {
    case 0b101: return false;                              // B / BL
    case 0b000: case 0b001: {
        if ((ins & 0x0FFFFFF0) == 0x012FFF10) return true; // BX Rm（そのまま実行して問題ない）
        if ((ins & 0x0FFFFFF0) == 0x012FFF30) return rm != 15;   // BLX Rm（戻り先は ldr pc で戻る位置ではないが、呼び出しとしては同じ）
        if (rn == 15) return false;
        if (op == 0b000 && !(ins & 0x10) && rm == 15) return false;          // レジスタ指定
        if (op == 0b000 && (ins & 0x90) == 0x10 && (rm == 15 || ((ins >> 8) & 0xF) == 15)) return false;
        if (op == 0b000 && (ins & 0x90) == 0x90 && rm == 15) return false;  // 乗算・LDRH など
        (void)rd;
        return true;
    }
    case 0b010: case 0b011:                                // LDR / STR
        if (rn == 15) return false;
        if (op == 0b011 && rm == 15) return false;
        if (!(ins & (1u << 20)) && rd == 15) return false; // STR pc
        return true;
    case 0b100:                                            // LDM / STM
        if (rn == 15) return false;
        if (!(ins & (1u << 20)) && (ins & 0x8000)) return false;   // STM で pc を保存
        return true;
    case 0b110:                                            // コプロセッサ / VFP のロード・ストア
        return rn != 15;
    default:
        return true;                                       // VFP 演算・SVC
    }
}

bool InGameCode(u32 addr) {
    return addr >= 0x00100000 && addr < 0x07000000 && Process::CheckAddress(addr, MEMPERM_READ | MEMPERM_EXECUTE) &&
           Process::CheckAddress(addr + 4, MEMPERM_READ | MEMPERM_EXECUTE);
}

void BuildStub(int i) {
    Bp &b = sBps[i];
    u32 *s = sStubs[i];
    s[0] = 0xE92D5FFF;   // stmfd sp!, {r0-r12, lr}
    s[1] = 0xE59F1008;   // ldr r1, [pc, #8]   -> s[5]
    s[2] = 0xE59F2008;   // ldr r2, [pc, #8]   -> s[6]
    s[3] = 0xE12FFF32;   // blx r2
    s[4] = 0xEA000001;   // b s[7]
    s[5] = (u32)i;
    s[6] = (u32)&BpCommon;
    s[7] = 0xE8BD5FFF;   // ldmfd sp!, {r0-r12, lr}
    s[8] = b.orig;       // 元の命令
    s[9] = 0xE51FF004;   // ldr pc, [pc, #-4]
    s[10] = b.addr + 4;
    FlushCode((u32)s, sizeof(sStubs[i]));
}

u32 MakeB(u32 from, u32 to) { return 0xEA000000 | (((to - (from + 8)) >> 2) & 0x00FFFFFF); }

void Arm(int i) {
    Bp &b = sBps[i];
    const u32 t = kTrampolines[i];
    Process::Patch(t, 0xE51FF004);        // ldr pc, [pc, #-4]
    Process::Patch(t + 4, (u32)sStubs[i]);
    FlushCode(t, 8);
    Process::Patch(b.addr, MakeB(b.addr, t));   // 1 命令だけ書き換える
    FlushCode(b.addr, 4);
    b.enabled = true;
}

void Disarm(int i) {
    Bp &b = sBps[i];
    Process::Patch(b.addr, b.orig);
    FlushCode(b.addr, 4);
    b.enabled = false;
}

// 中継の置き場所が空いているか（0 か、前にこのスロットで書いた中継）
bool TrampolineFree(int i) {
    const u32 t = kTrampolines[i];
    u32 a = 1, c = 1;
    Process::Read32(t, a);
    Process::Read32(t + 4, c);
    return (a == 0 && c == 0) || (a == 0xE51FF004 && c == (u32)sStubs[i]);
}

void ErrorBox(const std::string &text) {
    MessageBox(kBad << "エラー" << Color::White << "\n\n" + text)();
}

// 置けるか確かめて、置く。エラーなら文を返す
std::string TryAdd(u32 addr) {
    if (addr & 3) return "アドレスが 4 バイト境界ではありません。\n(Thumb コードには設定できません)";
    if (!InGameCode(addr)) return "有効なアドレスではありません。";
    for (const Bp &b : sBps)
        if (b.used && !b.freeAfterHit && b.addr == addr) return "このアドレスにはもう置いてあります。";
    for (u32 t : kTrampolines)
        if (addr >= t && addr < t + 8) return "有効なアドレスではありません。";
    u32 o = 0;
    Process::Read32(addr, o);
    if (!Relocatable(o))
        return Utils::Format("この位置には設定できません。\n\n%08X: %08X\n\n分岐命令 / PC 相対命令です。\n1 命令ずらしてください。", addr, o);
    int slot = -1;
    for (int i = 0; i < kMax; ++i) if (!sBps[i].used && TrampolineFree(i)) { slot = i; break; }
    if (slot < 0) return Utils::Format("これ以上追加できません（最大 %d）。", kMax);
    Bp &b = sBps[slot];
    b = Bp{};
    b.used = true;
    b.addr = addr;
    b.orig = o;
    BuildStub(slot);
    Arm(slot);
    return "";
}

void Remove(int i, bool running) {
    if (sBps[i].enabled) Disarm(i);
    if (running) sBps[i].freeAfterHit = true;
    else sBps[i] = Bp{};
}

// ---------------------------------------------------------------------------
// 当たったときの画面
// 当たったゲームのスレッドは BpOnHit で待つだけ。画面は専用のスレッド（sUiThread）が出す。
//  ・ボタンは HID の共有メモリから「今押されているボタン」を直接読み、前のフレームとの差で押した瞬間を取る。
//    CTRPF のスレッドもボタンを読み込んでいるが、こちらは読み込み（hidScanInput）をしないので取り合わない
//  ・キーボードは CTRPF のもの（自分でボタンを読み込む）を使わず、この画面の中の選択肢と 16 進の入力欄で行う
//  ・CTRPF のメニューは別スレッドなので、止まっている間も開ける。開いている間はこの画面を止め、閉じたら描き直す
// ---------------------------------------------------------------------------
struct Hit {
    u32 *regs;     // r0..r12, lr
    u32 index;
    u32 *cpsr;
    u32 threadId;
    s32 prio;
};

void Mono(const std::string &s, int x, int y, const Color &fg, const Color &bg = Color::Black) {
    int yy = y;
    Renderer::DrawString(s.c_str(), x, yy, fg, bg);
}

u32 ReadOr(u32 a, bool &ok) {
    u32 v = 0;
    ok = Process::CheckAddress(a, MEMPERM_READ) && Process::Read32(a, v);
    return v;
}

// ---- ボタン（HID 共有メモリを直接読む） ----
u32 RawHeld() {
    if (!hidSharedMem) return 0;
    const u32 id = hidSharedMem[4] & 7;
    return hidSharedMem[10 + id * 4];
}

struct Pad {
    u32 prev = 0;
    u32 pressed = 0;
    void Sync() { prev = RawHeld(); pressed = 0; }   // 今押しているボタンは「押した」にしない
    void Poll() { const u32 h = RawHeld(); pressed = h & ~prev; prev = h; }
    bool Hit(u32 k) const { return (pressed & k) != 0; }
};

void Frame() {
    Renderer::EndFrame();
    svcSleepThread(16 * 1000 * 1000);
}

bool MenuOpen() {
    PluginMenu *m = PluginMenu::GetRunningInstance();
    return m && m->IsOpen();
}

// ---- 画面を取る / 返す ----
// CTRPF の一時停止（ProcessImpl::Pause）から「描画の停止を待つ」を抜いたもの（止まったのが描画スレッドだと終わらないため）
bool sHolding = false;
bool sMenuContext = false;   // メニューから開いた Hex Editor（画面はメニューが持っている）

// Renderer::EndFrame は画面の切り替わり（VBlank）を待つ。VBlank を知らせるのは CTRPF の GSP 割り込みスレッドで、
// CTRPF は一時停止のときだけそれを動かす（OSDImpl::WaitFramePaused → GSP::ResumeInterruptReceiver）。
// 動かさずに描くと、最初の EndFrame で永遠に待つ（v1.0.81〜83 のフリーズの原因）。
// CTRPF の例外画面（ProcessImpl::ExceptionHandler）と同じく、画面を取る前に動かし、返したあとで止める
bool sReceiverOn = false;

void AcquireScreens() {
    ++ProcessImpl::IsPaused;
    ProcessImpl::Status |= CTRPluginFramework::Paused;
    if (!sReceiverOn) { CTRPluginFrameworkImpl::Services::GSP::ResumeInterruptReceiver(); sReceiverOn = true; }
    ScreenImpl::AcquireFromGsp();
    OSDImpl::UpdateScreens();
}

void ReleaseScreens() {
    ScreenImpl::Top->Release();
    ScreenImpl::Bottom->Release();
    if (sReceiverOn) { CTRPluginFrameworkImpl::Services::GSP::PauseInterruptReceiver(); sReceiverOn = false; }
    ProcessImpl::Status &= ~CTRPluginFramework::Paused;
    if (ProcessImpl::IsPaused) --ProcessImpl::IsPaused;
}

// 止めたときのゲームの上画面（描き直し用）
u8 *sSnap = nullptr;
u32 sSnapSize = 0;
void TakeSnapshot() {
    ::operator delete(sSnap);
    sSnapSize = ScreenImpl::Top->GetFrameBufferSize();
    sSnap = static_cast<u8 *>(::operator new(sSnapSize, std::nothrow));
    if (sSnap) std::memcpy(sSnap, ScreenImpl::Top->GetLeftFrameBuffer(), sSnapSize);
}
void DropSnapshot() { ::operator delete(sSnap); sSnap = nullptr; }

// メニューが開いていれば閉じるまで待ち、CTRPF が画面を返していたら取り直す
void HoldScreens(Pad &pad) {
    if (sMenuContext) return;
    bool again = false;
    while (MenuOpen()) { svcSleepThread(50 * 1000 * 1000); again = true; }
    if (!sHolding || ProcessImpl::IsPaused == 0) {
        // メニューを閉じると CTRPF は一時停止を全部解く（Play(true)）ので、もう一度取る
        if (PluginMenu *m = PluginMenu::GetRunningInstance()) m->SynchronizeWithFrame(false);
        AcquireScreens();
        TakeSnapshot();
        sHolding = true;
        again = true;
    }
    if (again) pad.Sync();
}

void Backdrop() {
    Renderer::SetTarget(TOP);
    if (sSnap) std::memcpy(ScreenImpl::Top->GetLeftFrameBuffer(), sSnap, sSnapSize);
    else Renderer::DrawRect(0, 0, 400, 240, Color::Black, true);
}

// ---- この画面の中の部品 ----
// 選択肢（上画面の中央の枠）。-1 = B
int Choose(Pad &pad, const std::string &title, const std::vector<std::string> &opts, const std::function<void()> &under) {
    int cur = 0;
    pad.Sync();
    for (;;) {
        HoldScreens(pad);
        pad.Poll();
        if (pad.Hit(KEY_B)) return -1;
        if (pad.Hit(KEY_A)) return cur;
        if (pad.Hit(KEY_DDOWN)) cur = (cur + 1) % (int)opts.size();
        if (pad.Hit(KEY_DUP)) cur = (cur + (int)opts.size() - 1) % (int)opts.size();
        under();
        const int w = 240, h = 30 + 16 * (int)opts.size(), x = (400 - w) / 2, y = (240 - h) / 2;
        Renderer::DrawRect(x, y, w, h, Color::Black, true);
        Renderer::DrawRect(x, y, w, h, Color::White, false);
        int ty = y + 4;
        Renderer::DrawSysString(title.c_str(), x + 6, ty, x + w - 4, Color::White);
        for (int i = 0; i < (int)opts.size(); ++i) {
            const bool sel = i == cur;
            if (sel) Renderer::DrawRect(x + 4, y + 24 + i * 16, w - 8, 16, kSel, true);
            int oy = y + 24 + i * 16;
            Renderer::DrawSysString(opts[i].c_str(), x + 10, oy, x + w - 4, sel ? Color::Black : Color::White);
        }
        Mono("A: OK  B: Cancel", x + 4, y + h + 2, Color::White);
        Frame();
    }
}

// 16 進の入力欄（digits 桁）。十字の左右で桁、上下で値、Y で 0、A で決定、B でやめる
bool EditHex(Pad &pad, const std::string &title, int digits, u32 &value, const std::function<void()> &under) {
    u32 v = value;
    int pos = digits - 1;   // 一番右の桁から
    pad.Sync();
    for (;;) {
        HoldScreens(pad);
        pad.Poll();
        if (pad.Hit(KEY_B)) return false;
        if (pad.Hit(KEY_A)) { value = v; return true; }
        if (pad.Hit(KEY_DLEFT)) pos = std::max(0, pos - 1);
        if (pad.Hit(KEY_DRIGHT)) pos = std::min(digits - 1, pos + 1);
        const int shift = (digits - 1 - pos) * 4;
        const u32 nib = (v >> shift) & 0xF;
        if (pad.Hit(KEY_DUP)) v = (v & ~(0xFu << shift)) | (((nib + 1) & 0xF) << shift);
        if (pad.Hit(KEY_DDOWN)) v = (v & ~(0xFu << shift)) | (((nib + 15) & 0xF) << shift);
        if (pad.Hit(KEY_Y)) v = 0;
        under();
        const int w = 280, h = 62, x = (400 - w) / 2, y = (240 - h) / 2;
        Renderer::DrawRect(x, y, w, h, Color::Black, true);
        Renderer::DrawRect(x, y, w, h, Color::White, false);
        int ty = y + 4;
        Renderer::DrawSysString(title.c_str(), x + 6, ty, x + w - 4, Color::White);
        const std::string txt = digits == 2 ? Utils::Format("%02X", v & 0xFF) : Utils::Format("%08X", v);
        const int tx = x + (w - digits * 12) / 2;
        for (int i = 0; i < digits; ++i)
            Mono(std::string(1, txt[i]), tx + i * 12, y + 28, i == pos ? Color::Black : Color::White, i == pos ? kSel : Color::Black);
        Mono("<>:digit ^v:value Y:0 A:OK B:Cancel", x + 4, y + h - 12, Color::White);
        Frame();
    }
}

// 簡単な Hex Editor（上画面）: 十字で移動、L/R で 0x100 ずつ、A で 1 バイト書く、X でアドレス指定、B で戻る
void HexEditorLoop(Pad &pad, u32 start) {
    u32 base = start & ~0xFu;
    int cur = (int)(start & 0xF);
    std::string msg;
    auto draw = [&]() {
        Renderer::SetTarget(TOP);
        Renderer::DrawRect(0, 0, 400, 240, Color::Black, true);
        Mono("Hex Editor", 2, 2, Color::White);
        for (int row = 0; row < 16; ++row) {
            const u32 ra = base + row * 16;
            Mono(Utils::Format("%08X", ra), 2, 16 + row * 12, kDim);
            for (int col = 0; col < 16; ++col) {
                const u32 a = ra + col;
                u8 v = 0;
                const bool ok = Process::CheckAddress(a, MEMPERM_READ) && Process::Read8(a, v);
                const bool sel = row * 16 + col == cur;
                Mono(ok ? Utils::Format("%02X", v) : "--", 58 + col * 18 + (col >= 8 ? 4 : 0), 16 + row * 12,
                     sel ? Color::Black : Color::White, sel ? kSel : Color::Black);
            }
        }
        Mono(msg.empty() ? Utils::Format("%08X", base + cur) : msg, 2, 212, kOrange);
        Mono("A: Edit | X: Jump | L/R: Page | B: Back", 2, 228, Color::White);
    };
    pad.Sync();
    for (;;) {
        HoldScreens(pad);
        pad.Poll();
        if (pad.Hit(KEY_B)) return;
        if (pad.Hit(KEY_DRIGHT)) { if (++cur > 0xFF) { cur -= 0x10; base += 0x10; } }
        if (pad.Hit(KEY_DLEFT)) { if (--cur < 0) { cur += 0x10; base -= 0x10; } }
        if (pad.Hit(KEY_DDOWN)) { if ((cur += 0x10) > 0xFF) { cur -= 0x10; base += 0x10; } }
        if (pad.Hit(KEY_DUP)) { if ((cur -= 0x10) < 0) { cur += 0x10; base -= 0x10; } }
        if (pad.Hit(KEY_R)) base += 0x100;
        if (pad.Hit(KEY_L)) base -= 0x100;
        if (pad.Hit(KEY_X)) {
            u32 a = base + cur;
            if (EditHex(pad, "移動するアドレス", 8, a, draw)) { base = (a & ~0xFu) - 0x80; cur = 0x80 + (int)(a & 0xF); }
        }
        if (pad.Hit(KEY_A)) {
            const u32 a = base + cur;
            u8 v = 0;
            if (!Process::CheckAddress(a, MEMPERM_READ | MEMPERM_WRITE) || !Process::Read8(a, v)) {
                msg = Utils::Format("%08X: write not allowed", a);
            } else {
                u32 nv = v;
                if (EditHex(pad, Utils::Format("%08X の値（1 バイト）", a), 2, nv, draw)) {
                    Process::Write8(a, (u8)nv);
                    FlushCode(a & ~3u, 4);
                    msg = Utils::Format("%08X: %02X -> %02X", a, v, (u8)nv);
                }
            }
        }
        draw();
        Frame();
    }
}

// ---- 止まっている BP（ゲームのスレッド → 画面のスレッド） ----
Hit sHit;
LightEvent sHitEvent;    // ゲームのスレッド → 画面のスレッド
LightEvent sResume;      // 画面のスレッド → ゲームのスレッド
Thread sUiThread = nullptr;

const char *kRegNames[17] = {"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12",
                             "sp", "lr", "pc", "cpsr"};

u32 RegValue(const Hit &h, int r) {
    if (r <= 12) return h.regs[r];
    if (r == 13) return (u32)(h.regs + 14);
    if (r == 14) return h.regs[13];
    if (r == 15) return sBps[h.index].addr;
    return *h.cpsr;
}

void DrawBpScreen(const Hit &h, int sel, const std::string &msg) {
    const Bp &bp = sBps[h.index];
    Backdrop();
    Mono("Registers", 2, 2, Color::White);
    for (int r = 0; r < 17; ++r) {
        const bool s = r == sel;
        Mono(Utils::Format("%-5s", (std::string(kRegNames[r]) + ":").c_str()), 2, 14 + r * 10, s ? Color::Black : Color::White, s ? kSel : Color::Black);
        Mono(Utils::Format("%08X", RegValue(h, r)), 38, 14 + r * 10, s ? Color::Black : Color::White, s ? kSel : Color::Black);
    }
    const u32 c = *h.cpsr;
    const u32 mode = c & 0x1F;
    Mono(Utils::Format("flags: %c%c%c%c %s %s", (c >> 31) & 1 ? 'N' : '-', (c >> 30) & 1 ? 'Z' : '-', (c >> 29) & 1 ? 'C' : '-',
                       (c >> 28) & 1 ? 'V' : '-', (c & 0x20) ? "THUMB" : "ARM", mode == 0x10 ? "USR" : mode == 0x1F ? "SYS" : "???"),
         2, 14 + 17 * 10, Color::White);
    Mono("Thread info", 2, 198, Color::White);
    Mono(Utils::Format("ID: %08X  Priority: %d", h.threadId, (int)h.prio), 2, 208, Color::White);
    const char *state = bp.freeAfterHit ? " (deleted)" : bp.enabled ? "" : " (off)";
    Mono(Utils::Format("BP: %08X  hit:%u%s", bp.addr, bp.hits, state), 2, 218, kOrange);

    const u32 sp = (u32)(h.regs + 14);
    Mono("Stacks", 200, 2, Color::White);
    for (int k = 0; k < 18; ++k) {
        bool ok;
        const u32 a = sp + k * 4;
        const u32 v = ReadOr(a, ok);
        Mono(ok ? Utils::Format("%08X: %08X", a, v) : Utils::Format("%08X: --------", a), 200, 14 + k * 10, Color::White);
    }
    Renderer::DrawRect(150, 196, 250, 18, Color::Black, true);
    int my = 197;
    Renderer::DrawSysString(msg.c_str(), 152, my, 398, Color::White);
    Mono("A: Register options | X: BP options | B: Close", 2, 230, Color::White);
}

void RunBpScreen(Hit &h) {
    Pad pad;
    int sel = 0;
    Bp &bp = sBps[h.index];
    std::string msg = Utils::Format("%08X: ブレークポイントで停止しました", bp.addr);
    auto draw = [&]() { DrawBpScreen(h, sel, msg); };
    pad.Sync();
    for (;;) {
        HoldScreens(pad);
        pad.Poll();
        if (pad.Hit(KEY_B)) return;
        if (pad.Hit(KEY_DDOWN)) sel = (sel + 1) % 17;
        if (pad.Hit(KEY_DUP)) sel = (sel + 16) % 17;
        if (pad.Hit(KEY_A)) {
            const int r = Choose(pad, Utils::Format("%s: %08X", kRegNames[sel], RegValue(h, sel)), {"値の変更", "Hex Editorを開く"}, draw);
            if (r == 0) {
                if (sel == 13 || sel == 15) {
                    msg = "sp と pc は変更できません";
                } else {
                    u32 v = RegValue(h, sel);
                    if (EditHex(pad, Utils::Format("%s の新しい値", kRegNames[sel]), 8, v, draw)) {
                        if (sel <= 12) h.regs[sel] = v;
                        else if (sel == 14) h.regs[13] = v;
                        else *h.cpsr = v;   // 続行時に反映されるのはフラグ（NZCVQ）だけ
                        msg = Utils::Format("%s = %08X", kRegNames[sel], v);
                    }
                }
            } else if (r == 1) {
                HexEditorLoop(pad, RegValue(h, sel));
            }
            pad.Sync();
        }
        if (pad.Hit(KEY_X)) {
            const int r = Choose(pad, Utils::Format("ブレークポイント: 0x%08X", bp.addr),
                                 {bp.enabled ? "無効にする" : "有効にする", "削除"}, draw);
            if (r == 0) {
                if (bp.enabled) { Disarm(h.index); msg = Utils::Format("%08X: ブレークポイントを無効にしました", bp.addr); }
                else if (!bp.freeAfterHit) { Arm(h.index); msg = Utils::Format("%08X: ブレークポイントを有効にしました", bp.addr); }
            } else if (r == 1) {
                const u32 a = bp.addr;
                Remove(h.index, true);
                msg = Utils::Format("%08X: ブレークポイントを削除しました", a);
            }
            pad.Sync();
        }
        draw();
        Frame();
    }
}

void UiThreadMain(void *) {
    for (;;) {
        LightEvent_Wait(&sHitEvent);
        RunBpScreen(sHit);
        DropSnapshot();
        if (sHolding) { ReleaseScreens(); sHolding = false; }
        if (PluginMenu *m = PluginMenu::GetRunningInstance()) m->SynchronizeWithFrame(true);
        LightEvent_Signal(&sResume);
    }
}

} // namespace

void BreakpointInit(PluginMenu &) {
    LightLock_Init(&sHitLock);
    LightEvent_Init(&sHitEvent, RESET_ONESHOT);
    LightEvent_Init(&sResume, RESET_ONESHOT);
    sLockInit = true;
    // 画面のスレッド（待っている間は何もしない）
    sUiThread = threadCreate(UiThreadMain, nullptr, 0x8000, 0x18, -2, true);
}

// ほかのツール（ウォッチポイント）から使う
void HexEditorOpen(u32 address) {
    // メニューから: 画面はメニューが持っているので、取らずに描く
    Pad pad;
    sMenuContext = true;
    HexEditorLoop(pad, address);
    sMenuContext = false;
}
std::string AddBreakpoint(u32 address) { return TryAdd(address); }

// ---------------------------------------------------------------------------
// メニュー: ブレークポイントの管理
// ---------------------------------------------------------------------------
void BreakpointMenu(MenuEntry *) {
    for (;;) {
        std::vector<std::string> opts{"ブレークポイントを追加"};
        std::vector<int> idx;
        for (int i = 0; i < kMax; ++i) {
            if (!sBps[i].used || sBps[i].freeAfterHit) continue;
            const std::string t = Utils::Format("0x%08X  hit:%u", sBps[i].addr, sBps[i].hits);
            opts.push_back(sBps[i].enabled ? (kGood << t) : (kOff << (t + "  (off)")));
            idx.push_back(i);
        }
        Keyboard kb("ブレークポイントの管理", opts);
        const int r = kb.Open();
        if (r < 0) return;
        if (r == 0) {
            Keyboard in("ブレークポイントを置くアドレス");
            in.IsHexadecimal(true);
            u32 a = 0;
            if (in.Open(a, a) < 0) continue;
            const std::string err = TryAdd(a);
            if (!err.empty()) ErrorBox(err);
            continue;
        }
        const int i = idx[r - 1];
        Keyboard sub(Utils::Format("ブレークポイント: 0x%08X\n\nヒット数: %u", sBps[i].addr, sBps[i].hits),
                     {sBps[i].enabled ? "無効にする" : "有効にする", "ヒット数を 0 にする", "削除"});
        const int s = sub.Open();
        if (s == 0) { if (sBps[i].enabled) Disarm(i); else Arm(i); }
        else if (s == 1) sBps[i].hits = 0;
        else if (s == 2) Remove(i, false);
    }
}

} // namespace dbg

// スタブから: regs = r0..r12, lr（14 ワード）、その次のアドレスが当たったときの sp
extern "C" void BpOnHit(u32 *regs, u32 index, u32 *cpsr) {
    using namespace dbg;
    using namespace CTRPluginFramework;
    if (index >= (u32)kMax || !sUiThread) return;
    LightLock_Lock(&sHitLock);   // 同時に当たったほかのスレッドは、前の BP が続行するまで待つ
    ++sBps[index].hits;
    u32 tid = 0;
    s32 prio = 0;
    svcGetThreadId(&tid, CUR_THREAD_HANDLE);         // 当たったスレッド（ここはゲームのスレッド）
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    sHit = Hit{regs, index, cpsr, tid, prio};
    // 止まったのが描画スレッドだと次のフレームが来ないので、CTRPF のループがフレームを待たないようにする（メニューを開けるように）
    if (PluginMenu *m = PluginMenu::GetRunningInstance()) m->SynchronizeWithFrame(false);
    LightEvent_Pulse(&OSDImpl::OnNewFrameEvent);
    LightEvent_Signal(&sHitEvent);
    LightEvent_Wait(&sResume);   // 画面のスレッドで B を押すまで
    if (sBps[index].freeAfterHit) sBps[index] = Bp{};
    LightLock_Unlock(&sHitLock);
}
