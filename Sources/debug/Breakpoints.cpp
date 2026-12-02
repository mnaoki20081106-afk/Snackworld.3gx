// C++20 / Breakpoints.cpp / CTRPF 3gx / Snack World — ブレークポイント管理
//
// 配布されていたツール（写真 2026-12-02）と同じやり方: CPU のブレークポイントではなく、
// 置いた場所の 2 命令を「ldr pc,[pc,#-4] / スタブのアドレス」に書き換える。
// スタブはレジスタを保存して BpCommon → BpOnHit を呼び、戻ったら元の 2 命令を実行して address+8 に戻る。
// そのため:
//  ・4 バイト境界だけ（Thumb は不可）
//  ・元の 2 命令に分岐 / PC 相対の命令があると置けない（別の場所で実行するため）
// 当たったら、そのスレッドを止めて上画面にレジスタ・スタックを出す（ゲームの描画も止まる）。
//  A: レジスタの操作（値の変更 / Hex Editor）  X: BP の操作（有効・無効 / 削除）  B: 閉じて続行
#include "DebugTools.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/OSDImpl.hpp"
#include "CTRPluginFrameworkImpl/System/ProcessImpl.hpp"
#include "CTRPluginFrameworkImpl/System/Screen.hpp"
#include "csvc.h"
#include <3ds.h>
#include <cstring>
#include <new>
#include <string>
#include <vector>

extern "C" {
void BpCommon(void);
void BpCallOnStack(void (*fn)(void *), void *arg, void *stackTop);
void BpOnHit(u32 *regs, u32 index, u32 *cpsr);
}

namespace dbg {
using namespace CTRPluginFramework;

namespace {

constexpr int kMax = 16;
constexpr int kStubWords = 12;

struct Bp {
    bool used = false;
    bool enabled = false;
    bool freeAfterHit = false;   // 止まっている間に削除された（スタブを実行中なので、戻ってから空ける）
    u32 addr = 0;
    u32 orig[2] = {0, 0};
    u32 hits = 0;
};

Bp sBps[kMax];
u32 sStubs[kMax][kStubWords] __attribute__((aligned(32)));   // プラグインのメモリ（CTRPF の Hook と同じく実行できる）
LightLock sHitLock;
bool sLockInit = false;
alignas(8) u8 sUiStack[0x10000];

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
    s[8] = b.orig[0];
    s[9] = b.orig[1];
    s[10] = 0xE51FF004;  // ldr pc, [pc, #-4]
    s[11] = b.addr + 8;
    FlushCode((u32)s, sizeof(sStubs[i]));
}

void Arm(int i) {
    Bp &b = sBps[i];
    Process::Patch(b.addr + 4, (u32)sStubs[i]);
    Process::Patch(b.addr, 0xE51FF004);   // ldr pc, [pc, #-4]
    FlushCode(b.addr, 8);
    b.enabled = true;
}

void Disarm(int i) {
    Bp &b = sBps[i];
    Process::Patch(b.addr, b.orig[0]);
    Process::Patch(b.addr + 4, b.orig[1]);
    FlushCode(b.addr, 8);
    b.enabled = false;
}

void ErrorBox(const std::string &text) {
    MessageBox(Color::Red << "エラー" << Color::White << "\n\n" + text)();
}

// 置けるか確かめて、置く。エラーなら文を返す
std::string TryAdd(u32 addr) {
    if (addr & 3) return "アドレスが 4 バイト境界ではありません。\n(Thumb コードには設定できません)";
    if (!InGameCode(addr)) return "有効なアドレスではありません。";
    for (const Bp &b : sBps)
        if (b.used && addr + 8 > b.addr && addr < b.addr + 8) return "ほかのブレークポイントと重なっています。";
    u32 o0 = 0, o1 = 0;
    Process::Read32(addr, o0);
    Process::Read32(addr + 4, o1);
    if (!Relocatable(o0) || !Relocatable(o1))
        return Utils::Format("この位置には設定できません。\n\n%08X: %08X\n%08X: %08X\n\n分岐命令 / PC 相対命令が含まれています。\n1、2 命令ずらしてください。",
                             addr, o0, addr + 4, o1);
    int slot = -1;
    for (int i = 0; i < kMax; ++i) if (!sBps[i].used) { slot = i; break; }
    if (slot < 0) return Utils::Format("これ以上追加できません（最大 %d）。", kMax);
    Bp &b = sBps[slot];
    b = Bp{};
    b.used = true;
    b.addr = addr;
    b.orig[0] = o0;
    b.orig[1] = o1;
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
// 当たったときの画面（止めたスレッドの上で、専用のスタックで動く）
// ---------------------------------------------------------------------------
struct Hit {
    u32 *regs;     // r0..r12, lr
    u32 index;
    u32 *cpsr;
};

const Color kOrange(255, 160, 40);
const Color kYellow(255, 230, 0);
const Color kDim(170, 170, 170);

void Mono(const std::string &s, int x, int y, const Color &fg, const Color &bg = Color::Black) {
    int yy = y;
    Renderer::DrawString(s.c_str(), x, yy, fg, bg);
}

u32 ReadOr(u32 a, bool &ok) {
    u32 v = 0;
    ok = Process::CheckAddress(a, MEMPERM_READ) && Process::Read32(a, v);
    return v;
}

// 簡単な Hex Editor（上画面）: 十字で移動、L/R で 0x100 ずつ、A で 1 バイト書く、X でアドレス指定、B で戻る
void HexEditor(u32 start) {
    u32 base = start & ~0xFu;
    int cur = (int)(start & 0xF);
    std::string msg;
    for (;;) {
        Controller::Update();
        if (Controller::IsKeyPressed(Key::B)) return;
        if (Controller::IsKeyPressed(Key::DPadRight)) { if (++cur > 0xFF) { cur -= 0x10; base += 0x10; } }
        if (Controller::IsKeyPressed(Key::DPadLeft)) { if (--cur < 0) { cur += 0x10; base -= 0x10; } }
        if (Controller::IsKeyPressed(Key::DPadDown)) { if ((cur += 0x10) > 0xFF) { cur -= 0x10; base += 0x10; } }
        if (Controller::IsKeyPressed(Key::DPadUp)) { if ((cur -= 0x10) < 0) { cur += 0x10; base -= 0x10; } }
        if (Controller::IsKeyPressed(Key::R)) base += 0x100;
        if (Controller::IsKeyPressed(Key::L)) base -= 0x100;
        if (Controller::IsKeyPressed(Key::X)) {
            Keyboard kb("移動するアドレス");
            kb.IsHexadecimal(true);
            u32 a = base + cur;
            if (kb.Open(a, a) >= 0) { base = (a & ~0xFu) - 0x80; cur = 0x80 + (int)(a & 0xF); }
        }
        if (Controller::IsKeyPressed(Key::A)) {
            const u32 a = base + cur;
            u8 v = 0;
            if (!Process::CheckAddress(a, MEMPERM_READ | MEMPERM_WRITE) || !Process::Read8(a, v)) {
                msg = Utils::Format("%08X: write not allowed", a);
            } else {
                Keyboard kb(Utils::Format("%08X の値（1 バイト）", a));
                kb.IsHexadecimal(true);
                u8 nv = v;
                if (kb.Open(nv, v) >= 0) {
                    Process::Write8(a, nv);
                    FlushCode(a & ~3u, 4);
                    msg = Utils::Format("%08X: %02X -> %02X", a, v, nv);
                }
            }
        }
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
                     sel ? Color::Black : Color::White, sel ? kYellow : Color::Black);
            }
        }
        Mono(msg.empty() ? Utils::Format("%08X", base + cur) : msg, 2, 212, kOrange);
        Mono("A: Edit | X: Jump | L/R: Page | B: Back", 2, 228, Color::White);
        Renderer::EndFrame();
        svcSleepThread(16 * 1000 * 1000);
    }
}

// 止めたときのゲームの上画面（キーボードなどを閉じたあとに描き直すため）
u8 *sSnap = nullptr;
u32 sSnapSize = 0;
void TakeSnapshot() {
    sSnapSize = ScreenImpl::Top->GetFrameBufferSize();
    sSnap = static_cast<u8 *>(::operator new(sSnapSize, std::nothrow));
    if (sSnap) std::memcpy(sSnap, ScreenImpl::Top->GetLeftFrameBuffer(), sSnapSize);
}
void DropSnapshot() { ::operator delete(sSnap); sSnap = nullptr; }
void Backdrop() {
    Renderer::SetTarget(TOP);
    if (sSnap) std::memcpy(ScreenImpl::Top->GetLeftFrameBuffer(), sSnap, sSnapSize);
    else Renderer::DrawRect(0, 0, 400, 240, Color::Black, true);
}

void BpScreen(void *arg) {
    Hit &h = *static_cast<Hit *>(arg);
    Bp &bp = sBps[h.index];
    static const char *names[17] = {"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12",
                                    "sp", "lr", "pc", "cpsr"};
    const u32 sp = (u32)(h.regs + 14);
    auto regValue = [&](int r) -> u32 {
        if (r <= 12) return h.regs[r];
        if (r == 13) return sp;
        if (r == 14) return h.regs[13];
        if (r == 15) return bp.addr;
        return *h.cpsr;
    };
    u32 threadId = 0;
    s32 prio = 0;
    svcGetThreadId(&threadId, CUR_THREAD_HANDLE);
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);

    int sel = 0;
    std::string msg = Utils::Format("%08X: ブレークポイントで停止しました", bp.addr);

    // 押しっぱなしのキーが離れるまで待つ
    for (int i = 0; i < 60; ++i) { Controller::Update(); if (!Controller::GetKeysDown()) break; svcSleepThread(16 * 1000 * 1000); }

    for (;;) {
        Controller::Update();
        if (Controller::IsKeyPressed(Key::B)) break;
        if (Controller::IsKeyPressed(Key::DPadDown)) sel = (sel + 1) % 17;
        if (Controller::IsKeyPressed(Key::DPadUp)) sel = (sel + 16) % 17;
        if (Controller::IsKeyPressed(Key::A)) {
            Keyboard kb(Utils::Format("%s: %08X", names[sel], regValue(sel)), {"値の変更", "Hex Editorを開く"});
            const int r = kb.Open();
            if (r == 0) {
                if (sel == 13 || sel == 15) {
                    msg = "sp と pc は変更できません";
                } else {
                    Keyboard in(Utils::Format("%s の新しい値", names[sel]));
                    in.IsHexadecimal(true);
                    u32 v = regValue(sel);
                    if (in.Open(v, v) >= 0) {
                        if (sel <= 12) h.regs[sel] = v;
                        else if (sel == 14) h.regs[13] = v;
                        else *h.cpsr = v;   // 続行時に反映されるのはフラグ（NZCVQ）だけ
                        msg = Utils::Format("%s = %08X", names[sel], v);
                    }
                }
            } else if (r == 1) {
                HexEditor(regValue(sel));
            }
        }
        if (Controller::IsKeyPressed(Key::X)) {
            Keyboard kb(Utils::Format("ブレークポイント: 0x%08X", bp.addr),
                        {bp.enabled ? "無効にする" : "有効にする", "削除"});
            const int r = kb.Open();
            if (r == 0) {
                if (bp.enabled) { Disarm(h.index); msg = Utils::Format("%08X: ブレークポイントを無効にしました", bp.addr); }
                else { Arm(h.index); msg = Utils::Format("%08X: ブレークポイントを有効にしました", bp.addr); }
            } else if (r == 1) {
                const u32 a = bp.addr;
                Remove(h.index, true);
                msg = Utils::Format("%08X: ブレークポイントを削除しました", a);
            }
        }

        // ---- 描画（ゲームの絵の上に、黒背景の文字で） ----
        Backdrop();
        Mono("Registers", 2, 2, Color::White);
        for (int r = 0; r < 17; ++r) {
            const bool s = r == sel;
            Mono(Utils::Format("%-5s", (std::string(names[r]) + ":").c_str()), 2, 14 + r * 10, s ? Color::Black : Color::White, s ? kYellow : Color::Black);
            Mono(Utils::Format("%08X", regValue(r)), 38, 14 + r * 10, s ? Color::Black : Color::White, s ? kYellow : Color::Black);
        }
        const u32 c = *h.cpsr;
        const u32 mode = c & 0x1F;
        const char *mname = mode == 0x10 ? "USR" : mode == 0x1F ? "SYS" : "???";
        Mono(Utils::Format("flags: %c%c%c%c %s %s", (c >> 31) & 1 ? 'N' : '-', (c >> 30) & 1 ? 'Z' : '-', (c >> 29) & 1 ? 'C' : '-',
                           (c >> 28) & 1 ? 'V' : '-', (c & 0x20) ? "THUMB" : "ARM", mname),
             2, 14 + 17 * 10, Color::White);
        Mono("Thread info", 2, 198, Color::White);
        Mono(Utils::Format("ID: %08X  Priority: %d", threadId, (int)prio), 2, 208, Color::White);
        Mono(Utils::Format("BP: %08X  hit:%u%s", bp.addr, bp.hits, bp.used && !bp.freeAfterHit ? (bp.enabled ? "" : " (off)") : " (deleted)"),
             2, 218, kOrange);

        Mono("Stacks", 200, 2, Color::White);
        for (int k = 0; k < 18; ++k) {
            bool ok;
            const u32 a = sp + k * 4;
            const u32 v = ReadOr(a, ok);
            Mono(ok ? Utils::Format("%08X: %08X", a, v) : Utils::Format("%08X: --------", a), 200, 14 + k * 10, Color::White);
        }
        // メッセージ（固定幅で消してから）
        Renderer::DrawRect(150, 196, 250, 18, Color::Black, true);
        int my = 197;
        Renderer::DrawSysString(msg.c_str(), 152, my, 398, Color::White);
        Mono("A: Register options | X: BP options | B: Close", 2, 230, Color::White);
        Renderer::EndFrame();
        svcSleepThread(16 * 1000 * 1000);
    }
}

// CTRPF の一時停止（ProcessImpl::Pause）から「描画の停止を待つ」を抜いたもの。
// 当たったスレッドが描画スレッドだと、待つと二度と終わらないため
void AcquireScreens() {
    ++ProcessImpl::IsPaused;
    ProcessImpl::Status |= CTRPluginFramework::Paused;
    ScreenImpl::AcquireFromGsp();
    OSDImpl::UpdateScreens();
}

void ReleaseScreens() {
    ScreenImpl::Top->Release();
    ScreenImpl::Bottom->Release();
    ProcessImpl::Status &= ~CTRPluginFramework::Paused;
    if (ProcessImpl::IsPaused) --ProcessImpl::IsPaused;
}

void UiEntry(void *arg) {
    AcquireScreens();
    TakeSnapshot();
    BpScreen(arg);
    DropSnapshot();
    ReleaseScreens();
}

} // namespace

// ---------------------------------------------------------------------------
// メニュー: ブレークポイントの管理
// ---------------------------------------------------------------------------
void BreakpointMenu(MenuEntry *) {
    if (!sLockInit) { LightLock_Init(&sHitLock); sLockInit = true; }
    for (;;) {
        std::vector<std::string> opts{"ブレークポイントを追加"};
        std::vector<int> idx;
        for (int i = 0; i < kMax; ++i) {
            if (!sBps[i].used || sBps[i].freeAfterHit) continue;
            const std::string t = Utils::Format("0x%08X  hit:%u", sBps[i].addr, sBps[i].hits);
            opts.push_back(sBps[i].enabled ? (Color::Green << t) : (Color::Gray << (t + "  (off)")));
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
    if (index >= (u32)kMax) return;
    if (!sLockInit) { LightLock_Init(&sHitLock); sLockInit = true; }
    LightLock_Lock(&sHitLock);   // 同時に当たったほかのスレッドは、前の画面が閉じるまで待つ
    // メニューが開いている間は待つ（画面を取り合わないように）
    while (ProcessImpl::IsPaused) svcSleepThread(50 * 1000 * 1000);
    ++sBps[index].hits;
    Hit h{regs, index, cpsr};
    BpCallOnStack(UiEntry, &h, sUiStack + sizeof(sUiStack));
    if (sBps[index].freeAfterHit) sBps[index] = Bp{};
    LightLock_Unlock(&sHitLock);
}
