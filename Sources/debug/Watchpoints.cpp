// C++20 / Watchpoints.cpp / CTRPF 3gx / Snack World — ウォッチポイント管理
//
// 作りは CTRPF 0.7.4 に入っている WatchPointManager（Library/source/CTRPluginFrameworkImpl/Menu/WatchPointManager.cpp、
// メニューにはつながっていない）に合わせる:
//  ・公式 Luma の svcKernelSetState 0x10003（モニタモード）/ 0x10004（解除）/ 0x10005・0x10006（WP0・WP1 を設定）
//  ・コンテキスト ID・DSCR・WFAR は svcCustomBackdoor で読む
//  ・例外ハンドラはメインスレッドの TLS+0x40 に置く（ほかのスレッドで起きてもこれが呼ばれる）
//  ・ウォッチポイントで止まったら、当たった命令 = WFAR - 8（Thumb は +4）を記録して、そのまま続行（ReturnFromException）
//  ・ウォッチポイント以外の例外は CTRPF の元のハンドラ（ProcessImpl::ExceptionHandler）へ渡す
//    （判定に DFSR = デバッグイベント も足した）
// CTRPF の元の実装からの違い:
//  ・FAR（実際にアクセスしたアドレス）とウォッチポイントの比較を、同じ 4 バイトの中なら一致にした
//    （元は完全一致で、1 バイトの WP に 4 バイトでアクセスされると見つからず、例外を投げ直していた）
//  ・当たった命令の記録は固定の配列（例外の中で new しない）。新しい命令は OSD で知らせる（描画のコールバックから）
//
// 画面は配布されていたツール（写真 2026-12-02）に寄せる:
//  「ウォッチポイント管理: / 追加されたアドレスの数: N/2」 [アドレスを追加] [0x… (WP0)]
//  追加: Address → size（1Byte / 2Bytes / 4Bytes / Float / String）→ 監視種類（Read / Write / ReadWrite）
//  アドレスを選ぶ: アドレスの変更 / 書式の変更 / ヒットしたアドレス / Hex Editorを開く / アドレスを削除
#include "DebugTools.hpp"
#include "CTRPluginFrameworkImpl/System/ProcessImpl.hpp"
#include "csvc.h"
#include <3ds.h>
#include <string>
#include <vector>

namespace dbg {
using namespace CTRPluginFramework;

namespace {

constexpr int kMaxHits = 64;          // ウォッチポイントごとに覚えておく命令の数
constexpr u32 kDscrWatchpoint = 2;    // DSCR[5:2] = 0b0010

enum Kind : u32 { Disabled = 0, Read = 1, Write = 2, ReadWrite = 3 };
enum Format : u32 { F1Byte, F2Bytes, F4Bytes, FFloat, FString };
const char *kFormatNames[] = {"1Byte", "2Bytes", "4Bytes", "Float", "String"};
const u32 kFormatSize[] = {1, 2, 4, 4, 4};   // String は 4 バイト（CPU のウォッチポイントは 1 ワードの中だけ）
const char *kKindNames[] = {"", "Read", "Write", "ReadWrite"};

struct HitPc { u32 pc; u32 count; };

struct Wp {
    bool used = false;
    u32 addr = 0;
    Format format = F4Bytes;
    Kind kind = Read;
    u32 total = 0;
    int nHits = 0;
    bool overflow = false;   // kMaxHits を超えた（新しい命令はもう記録しない）
    HitPc hits[kMaxHits];
};

Wp sWp[2];
bool sInit = false;
u32 sContextId = 0;
LightLock sLock;

// 新しく当たった命令（例外の中で積み、OSD のコールバックで知らせる）
struct Notice { int id; u32 pc; };
Notice sQueue[16];
volatile u32 sQHead = 0, sQTail = 0;

u32 K_GetDscr(void) { u32 v; __asm__ __volatile__("mrc p14, 0, %[val], c0, c1, 0" : [val] "=r"(v)); return v; }
u32 K_GetWfar(void) { u32 v; __asm__ __volatile__("mrc p15, 0, %[val], c6, c0, 1" : [val] "=r"(v)); return v; }
u32 K_GetCtxId(void) { u32 v; __asm__ __volatile__("mrc p15, 0, %[val], c13, c0, 1" : [val] "=r"(v)); return v; }

void Record(int id, u32 pc) {
    Wp &w = sWp[id];
    ++w.total;
    for (int i = 0; i < w.nHits; ++i)
        if (w.hits[i].pc == pc) { ++w.hits[i].count; return; }
    if (w.nHits >= kMaxHits) { w.overflow = true; return; }
    w.hits[w.nHits++] = HitPc{pc, 1};
    const u32 next = (sQTail + 1) % 16;
    if (next != sQHead) { sQueue[sQTail] = Notice{id, pc}; sQTail = next; }
}

void WpExceptionHandler(ERRF_ExceptionInfo *excep, CpuRegisters *regs) {
    // ウォッチポイント = データアボートで、DFSR の状態が「デバッグイベント」(0b00010)、DSCR の入り方がウォッチポイント。
    // DSCR だけだと前回のウォッチポイントの値が残っていることがあるので、DFSR も見る（CTRPF の元の実装は DSCR だけ）
    const bool debugAbort = excep->type == ERRF_EXCEPTION_DATA_ABORT && (excep->fsr & 0x40F) == 0x2;
    if (!debugAbort || ((svcCustomBackdoor((void *)K_GetDscr) >> 2) & 0xF) != kDscrWatchpoint)
        ProcessImpl::ExceptionHandler(excep, regs);   // ふつうの例外は CTRPF へ

    const u32 thumb = (regs->cpsr & 0x20) >> 5;
    const u32 pc = svcCustomBackdoor((void *)K_GetWfar) - 8 + thumb * 4;
    LightLock_Lock(&sLock);
    for (int id = 0; id < 2; ++id)
        if (sWp[id].used && (excep->far & ~3u) == (sWp[id].addr & ~3u)) { Record(id, pc); break; }
    LightLock_Unlock(&sLock);
    if (thumb) {   // CTRPF の元の実装と同じ: Thumb は T を落として pc の bit0 で戻る
        regs->cpsr &= ~0x20;
        regs->pc += 1;
    }
    ProcessImpl::ReturnFromException(regs);
}

void Initialize() {
    if (sInit) return;
    LightLock_Init(&sLock);
    svcKernelSetState(0x10003);      // モニタモードのデバッグを有効に
    svcKernelSetState(0x10004, 0);   // WP0 を解除
    svcKernelSetState(0x10004, 1);   // WP1 を解除
    sContextId = svcCustomBackdoor((void *)K_GetCtxId, 0, 0, 0);
    *(u32 *)(ProcessImpl::MainThreadTls + 0x40) = (u32)WpExceptionHandler;
    *(u32 *)(ProcessImpl::MainThreadTls + 0x44) = 1;   // 例外が起きたスレッドのスタックで
    *(u32 *)(ProcessImpl::MainThreadTls + 0x48) = 1;
    sInit = true;
}

void Apply(int id) {
    Wp &w = sWp[id];
    const u32 offset = w.addr & 3, size = kFormatSize[w.format];
    const u32 select = ((1u << size) - 1) << offset;
    const u32 wcr = (1u << 20) |               // BRP とつなぐ
                    ((4u + id) << 16) |        // つなぐ BRP（4 / 5、コンテキスト ID で比べる）
                    (select << 5) |            // バイト選択
                    ((u32)w.kind << 3) |       // Read / Write / ReadWrite
                    (2u << 1) |                // ユーザーモードだけ
                    1u;                        // 有効
    svcKernelSetState(id == 0 ? 0x10005 : 0x10006, w.addr & ~3u, wcr, sContextId);
}

void Clear(int id) {
    svcKernelSetState(0x10004, id);
    sWp[id] = Wp{};
}

void ErrorBox(const std::string &text) {
    MessageBox(Color(221, 46, 68) << "エラー" << Color::White << "\n\n" + text)();
}

bool AskAddress(u32 start, u32 &out) {
    for (;;) {
        Keyboard kb("Address:");
        kb.IsHexadecimal(true);
        u32 v = start;
        if (kb.Open(v, start) < 0) return false;
        if (Process::CheckAddress(v, MEMPERM_READ)) { out = v; return true; }
        ErrorBox("有効なアドレスではありません。");
        start = v;
    }
}

bool AskFormat(u32 addr, Format cur, Format &out) {
    for (;;) {
        Keyboard kb("size:", {"1Byte", "2Bytes", "4Bytes", "Float", "String"});
        kb.ChangeSelectedEntry((int)cur);
        const int r = kb.Open();
        if (r < 0) return false;
        if ((addr & 3) + kFormatSize[r] > 4) {
            ErrorBox("4バイト境界をまたぐため、このアドレスには設定できません。");
            continue;
        }
        out = (Format)r;
        return true;
    }
}

bool AskKind(Kind cur, Kind &out) {
    Keyboard kb("監視種類の変更", {"Read", "Write", "ReadWrite"});
    kb.ChangeSelectedEntry((int)cur - 1);
    const int r = kb.Open();
    if (r < 0) return false;
    out = (Kind)(r + 1);
    return true;
}

std::string Label(int id) { return Utils::Format("0x%08X (WP%d)", sWp[id].addr, id); }

bool Duplicate(int self, u32 addr) {
    for (int i = 0; i < 2; ++i)
        if (i != self && sWp[i].used && (sWp[i].addr & ~3u) == (addr & ~3u)) return true;
    return false;
}

void HitList(int id) {
    for (;;) {
        std::vector<HitPc> list;
        LightLock_Lock(&sLock);
        list.assign(sWp[id].hits, sWp[id].hits + sWp[id].nHits);
        const bool over = sWp[id].overflow;
        LightLock_Unlock(&sLock);
        std::vector<std::string> opts;
        for (const HitPc &h : list) opts.push_back(Utils::Format("0x%08X  x%u", h.pc, h.count));
        opts.push_back("記録を消す");
        Keyboard kb(Utils::Format("ヒットしたアドレス:\nユニーク命令数: %d%s", (int)list.size(), over ? "（上限）" : ""), opts);
        const int r = kb.Open();
        if (r < 0) return;
        if (r == (int)list.size()) {
            LightLock_Lock(&sLock);
            sWp[id].nHits = 0; sWp[id].total = 0; sWp[id].overflow = false;
            LightLock_Unlock(&sLock);
            continue;
        }
        const u32 pc = list[r].pc;
        Keyboard sub(Utils::Format("命令: 0x%08X\n回数: %u", pc, list[r].count), {"Hex Editorを開く", "ブレークポイントを置く"});
        const int s = sub.Open();
        if (s == 0) HexEditorOpen(pc);
        else if (s == 1) {
            const std::string err = AddBreakpoint(pc);
            if (err.empty()) MessageBox(Utils::Format("0x%08X にブレークポイントを置きました。", pc))();
            else ErrorBox(err);
        }
    }
}

bool DrawNotices(const Screen &scr) {
    if (!scr.IsTop) return false;
    while (sQHead != sQTail) {
        const Notice n = sQueue[sQHead];
        sQHead = (sQHead + 1) % 16;
        OSD::Notify(Utils::Format("WP%d hit: 0x%08X", n.id, n.pc));
    }
    return false;
}

} // namespace

void WatchpointInit() { OSD::Run(DrawNotices); }

void WatchpointMenu(MenuEntry *) {
    Initialize();
    for (;;) {
        const int count = (int)sWp[0].used + (int)sWp[1].used;
        std::vector<std::string> opts{"アドレスを追加"};
        std::vector<int> ids;
        for (int i = 0; i < 2; ++i) if (sWp[i].used) { opts.push_back(Color(120, 177, 89) << Label(i)); ids.push_back(i); }
        Keyboard kb(Utils::Format("ウォッチポイント管理:\n\n追加されたアドレスの数: %d/2", count), opts);
        const int r = kb.Open();
        if (r < 0) return;

        if (r == 0) {
            if (count >= 2) { ErrorBox("これ以上追加できません（最大 2）。"); continue; }
            u32 a;
            Format f;
            Kind k;
            if (!AskAddress(0, a) || !AskFormat(a, F4Bytes, f) || !AskKind(Read, k)) continue;
            const int id = sWp[0].used ? 1 : 0;
            if (Duplicate(id, a)) { ErrorBox("同じ 4 バイトの中にもうウォッチポイントがあります。"); continue; }
            LightLock_Lock(&sLock);
            sWp[id] = Wp{};
            sWp[id].used = true; sWp[id].addr = a; sWp[id].format = f; sWp[id].kind = k;
            LightLock_Unlock(&sLock);
            Apply(id);
            continue;
        }

        const int id = ids[r - 1];
        Wp &w = sWp[id];
        Keyboard sub(Utils::Format("アドレスの設定:\n\nアドレス: %s\n書式: %s (%s)\nヒット数: %u",
                                   Label(id).c_str(), kFormatNames[w.format], kKindNames[w.kind], w.total),
                     {"アドレスの変更", "書式の変更", "ヒットしたアドレス", "Hex Editorを開く", "アドレスを削除"});
        const int s = sub.Open();
        if (s == 0) {
            u32 a;
            if (!AskAddress(w.addr, a)) continue;
            if ((a & 3) + kFormatSize[w.format] > 4) { ErrorBox("4バイト境界をまたぐため、このアドレスには設定できません。"); continue; }
            if (Duplicate(id, a)) { ErrorBox("同じ 4 バイトの中にもうウォッチポイントがあります。"); continue; }
            LightLock_Lock(&sLock);
            w.addr = a; w.nHits = 0; w.total = 0; w.overflow = false;
            LightLock_Unlock(&sLock);
            Apply(id);
        } else if (s == 1) {
            Format f;
            Kind k;
            if (!AskFormat(w.addr, w.format, f) || !AskKind(w.kind, k)) continue;
            w.format = f; w.kind = k;
            Apply(id);
        } else if (s == 2) {
            HitList(id);
        } else if (s == 3) {
            HexEditorOpen(w.addr);
        } else if (s == 4) {
            LightLock_Lock(&sLock);
            Clear(id);
            LightLock_Unlock(&sLock);
        }
    }
}

// 検索 / Hex Editor から: address に WP を足す。大きさの初期値は size（Float なら Float）。
// 書式と監視種類は管理画面と同じ画面で選ぶ（4 バイト境界をまたぐ大きさは AskFormat が断る）
void AddWatchpointAt(u32 address, u32 size, bool isFloat) {
    Initialize();
    if (sWp[0].used && sWp[1].used) { ErrorBox("これ以上追加できません（最大 2）。"); return; }
    const int id = sWp[0].used ? 1 : 0;
    if (Duplicate(id, address)) { ErrorBox("同じ 4 バイトの中にもうウォッチポイントがあります。"); return; }
    Format def = isFloat ? FFloat : size == 1 ? F1Byte : size == 2 ? F2Bytes : F4Bytes;
    if ((address & 3) + kFormatSize[def] > 4) def = (address & 1) ? F1Byte : F2Bytes;
    Format f;
    Kind k;
    if (!AskFormat(address, def, f) || !AskKind(Read, k)) return;
    LightLock_Lock(&sLock);
    sWp[id] = Wp{};
    sWp[id].used = true; sWp[id].addr = address; sWp[id].format = f; sWp[id].kind = k;
    LightLock_Unlock(&sLock);
    Apply(id);
    MessageBox(Color(120, 177, 89) << Label(id) << Color::White << Utils::Format("\n\n%s / %s を追加しました。", kFormatNames[f], kKindNames[k]))();
}

} // namespace dbg
