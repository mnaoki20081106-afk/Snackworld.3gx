// 外付けモジュールのテスト（アップデーターを 3gx から切り離すための確認）
// 1) プラグインの枠の外（0x07500000〜、システム領域）に何 MB 借りられるか
// 2) ext/updater_test.bin をそこに読み込んで実行できるか（呼び返し・読み書き込み）
#include "ExtTest.hpp"
#include <3ds.h>
#include <cstring>
#include "csvc.h"
#include <CTRPluginFramework.hpp>

namespace SW {
using namespace CTRPluginFramework;

namespace {
constexpr u32 kAddr = 0x07500000;
constexpr const char *kFile = "ext/updater_test.bin";

struct ExtApi {
    u32 version;
    void (*print)(const char *s);
};
std::string gPrinted;
void Print(const char *s) { gPrinted = s; }

Result Alloc(u32 size, u32 &out) {
    return svcControlMemoryUnsafe(&out, kAddr, size, static_cast<MemOp>(MEMOP_REGION_SYSTEM | MEMOP_ALLOC),
                                  static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE));
}
void Free(u32 size) {
    svcControlMemoryUnsafe(nullptr, kAddr, size, MEMOP_FREE, static_cast<MemPerm>(0));
}
} // namespace

void ExtTest(MenuEntry *) {
    std::string r;
    // 1) 借りられる最大（4 MB から 256 KB ずつ下げる。確かめたらすぐ返す）
    u32 maxOk = 0;
    for (u32 sz = 0x400000; sz >= 0x40000; sz -= 0x40000) {
        u32 p = 0;
        if (R_SUCCEEDED(Alloc(sz, p)) && p) { Free(sz); maxOk = sz; break; }
    }
    r += Utils::Format("借りられる最大: %lu KB\n", (unsigned long)(maxOk / 1024));

    // 2) 読み込んで実行
    File f;
    if (File::Open(f, kFile, File::READ) != 0) {
        MessageBox("外付けテスト", r + kFile + " がありません（3gxを更新で入ります）")();
        return;
    }
    const u32 fsize = (u32)f.GetSize();
    const u32 size = (fsize + 0x10000 + 0xFFF) & ~0xFFFu;   // ファイル + .bss の余裕
    u32 p = 0;
    Result rc = Alloc(size, p);
    if (R_FAILED(rc) || !p) {
        f.Close();
        MessageBox("外付けテスト", r + Utils::Format("確保に失敗 (0x%08lX)", (unsigned long)rc))();
        return;
    }
    std::memset(reinterpret_cast<void *>(kAddr), 0, size);
    const int rd = f.Read(reinterpret_cast<void *>(kAddr), fsize);
    f.Close();
    if (rd != 0) {
        Free(size);
        MessageBox("外付けテスト", r + "読み込みに失敗")();
        return;
    }
    svcFlushProcessDataCache(CUR_PROCESS_HANDLE, kAddr, size);
    Handle proc = Process::GetHandle();
    rc = svcControlProcessMemory(proc, kAddr, kAddr, size, MEMOP_PROT,
                                 static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE | MEMPERM_EXECUTE));
    r += Utils::Format("実行権限: 0x%08lX\n", (unsigned long)rc);
    if (R_FAILED(rc)) {
        Free(size);
        MessageBox("外付けテスト", r + "実行権限を付けられないので呼ばない")();
        return;
    }
    svcInvalidateEntireInstructionCache();
    ExtApi api{ 1, Print };
    using Entry = u32 (*)(const ExtApi *);
    const u32 ret = reinterpret_cast<Entry>(kAddr)(&api);
    Free(size);
    r += Utils::Format("戻り値: %08lX（期待 E000076E）\n", (unsigned long)ret);
    r += "呼び返し: " + (gPrinted.empty() ? std::string("なし") : gPrinted);
    MessageBox("外付けテスト", r + (ret == 0xE000076E && !gPrinted.empty() ? "\n\n成功" : "\n\n失敗"))();
}

} // namespace SW
