// 「3gxを更新」: アップデーター（3gx の後ろに付いている。無ければ ext/updater.bin）を押した時だけ読み込んで動かす。
// 通信（curl / mbedTLS）は 3gx に入れない（常に約 650 KB 使っていた）。終わったら借りたメモリを全部返す
#include "Updater.hpp"
#include "Plugin.hpp"
#include "Pack.hpp"
#include <3ds.h>
#include <cstring>
#include "csvc.h"
#include "CTRPluginFrameworkImpl/Graphics/Renderer.hpp"
#include "CTRPluginFrameworkImpl/Graphics/Window.hpp"
#include "CTRPluginFrameworkImpl/Preferences.hpp"
#include "../tools/ext/updater/ExtApi.h"

namespace SW {
namespace Updater {
using namespace CTRPluginFramework;

namespace {
constexpr const char *kExtFile = "ext/updater.bin";

bool Borrow(u32 addr, u32 size) {
    u32 out = 0;
    return R_SUCCEEDED(svcControlMemoryUnsafe(&out, addr, size, static_cast<MemOp>(MEMOP_REGION_SYSTEM | MEMOP_ALLOC),
                                              static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE))) && out;
}
void GiveBack(u32 addr, u32 size) {
    svcControlMemoryUnsafe(nullptr, addr, size, MEMOP_FREE, static_cast<MemPerm>(0));
}

// --- 外付け側から呼ばれる関数 ---
int HostMessage(const char *title, const char *text, int yesNo) {
    return MessageBox(title, text, yesNo ? DialogType::DialogYesNo : DialogType::DialogOk)() ? 1 : 0;
}
void HostNotify(const char *text) { OSD::Notify(text); }
void *HostFileOpen(const char *path, int create) {
    File *f = new File();
    if (File::Open(*f, path, create ? File::RWC : File::READ) != File::OPResult::SUCCESS) { delete f; return nullptr; }
    return f;
}
int HostFileRead(void *f, void *buf, u32 n) { return static_cast<File *>(f)->Read(buf, n) == File::OPResult::SUCCESS ? 0 : -1; }
int HostFileWrite(void *f, const void *buf, u32 n) { return static_cast<File *>(f)->Write(buf, n) == File::OPResult::SUCCESS ? 0 : -1; }
u64 HostFileSize(void *f) { return static_cast<File *>(f)->GetSize(); }
void HostFileClose(void *f) { File *p = static_cast<File *>(f); p->Flush(); p->Close(); delete p; }
int HostFileExists(const char *p) { return File::Exists(p); }
int HostFileRemove(const char *p) { return static_cast<int>(File::Remove(p)) == 0 ? 0 : -1; }
int HostFileRename(const char *a, const char *b) { return static_cast<int>(File::Rename(a, b)) == 0 ? 0 : -1; }
int HostDirExists(const char *p) { return Directory::IsExists(p); }
int HostDirCreate(const char *p) { return static_cast<int>(Directory::Create(p)) == 0 ? 0 : -1; }

// 進み具合の画面。配置と色は Mana.3gx のアップデートと同じ
void HostProgress(const char *title, const char *line, uint32_t permille, const char *line2, const char *line3, int canCancel) {
    const Color text = Preferences::Settings.MainTextColor, back(0x28, 0x28, 0x30), bar(0x7F, 0xC8, 0xFF);
    const auto put = [&](const char *s, int x, int y) { if (*s) Renderer::DrawSysString(s, x, y, 355, text); };
    Renderer::SetTarget(TOP);
    Window::TopWindow.Draw(title);
    put(line, 45, 52);
    Renderer::DrawRect(45, 82, 310, 22, back, true);
    const int w = static_cast<int>((permille > 1000 ? 1000 : permille) * 306 / 1000);
    if (w > 0) Renderer::DrawRect(47, 84, w, 18, bar, true);
    Renderer::DrawRect(45, 82, 310, 22, text, false);
    put(line2, 45, 114);
    put(line3, 45, 138);
    Renderer::SetTarget(BOTTOM);
    Window::BottomWindow.Draw();
    if (canCancel) put("\uE001: キャンセル", 35, 35);
    Renderer::EndFrame();
}
int HostCancelKey(void) {
    Controller::Update();
    if (Controller::IsKeyDown(Key::B)) return 1;
    if (!Touch::IsDown()) return 0;
    const UIntVector p = Touch::GetPosition();   // 下画面の ✕
    return p.x >= 270 && p.x < 300 && p.y >= 20 && p.y < 50 ? 1 : 0;
}
} // namespace

void Run(MenuEntry *) {
    File f;
    u32 at = 0, fsize = 0;
    if (!Pack::Open("updater", f, at, fsize)) {
        if (File::Open(f, kExtFile, File::READ) == File::OPResult::SUCCESS) fsize = static_cast<u32>(f.GetSize());
        else {
            MessageBox("アップデート", "3gx の中のアップデーターを読めませんでした。\n3gx を入れ直してください")();
            return;
        }
    }
    if (fsize == 0 || fsize > EXT_UPDATER_REGION - 0x80000) {
        MessageBox("アップデート", "アップデーターの大きさが不正です")();
        return;
    }
    if (!Borrow(EXT_UPDATER_BASE, EXT_UPDATER_REGION)) {
        MessageBox("アップデート", "アップデーター用のメモリを借りられませんでした")();
        return;
    }
    if (!Borrow(EXT_SOC_BASE, EXT_SOC_SIZE)) {
        GiveBack(EXT_UPDATER_BASE, EXT_UPDATER_REGION);
        MessageBox("アップデート", "通信用のメモリを借りられませんでした")();
        return;
    }
    std::memset(reinterpret_cast<void *>(EXT_UPDATER_BASE), 0, EXT_UPDATER_REGION);
    const bool readOk = f.Read(reinterpret_cast<void *>(EXT_UPDATER_BASE), fsize) == File::OPResult::SUCCESS;
    f.Close();
    u32 result = EXT_RESULT_DONE;
    Result rc = -1;
    if (readOk) {
        svcFlushProcessDataCache(CUR_PROCESS_HANDLE, EXT_UPDATER_BASE, EXT_UPDATER_REGION);
        rc = svcControlProcessMemory(Process::GetHandle(), EXT_UPDATER_BASE, EXT_UPDATER_BASE, EXT_UPDATER_REGION, MEMOP_PROT,
                                     static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE | MEMPERM_EXECUTE));
    }
    if (readOk && R_SUCCEEDED(rc)) {
        svcInvalidateEntireInstructionCache();
        ExtHostApi api{};
        api.version = EXT_API_VERSION;
        api.pluginVersion = PLUGIN_VERSION;
        api.regionBase = EXT_UPDATER_BASE; api.regionSize = EXT_UPDATER_REGION;
        api.socBase = EXT_SOC_BASE; api.socSize = EXT_SOC_SIZE;
        api.message = HostMessage; api.notify = HostNotify;
        api.fileOpen = HostFileOpen; api.fileRead = HostFileRead; api.fileWrite = HostFileWrite;
        api.fileSize = HostFileSize; api.fileClose = HostFileClose; api.fileExists = HostFileExists;
        api.fileRemove = HostFileRemove; api.fileRename = HostFileRename;
        api.dirExists = HostDirExists; api.dirCreate = HostDirCreate;
        api.progressMagic = EXT_PROGRESS_MAGIC; api.progress = HostProgress; api.cancelKey = HostCancelKey;
        using Entry = u32 (*)(const ExtHostApi *);
        result = reinterpret_cast<Entry>(EXT_UPDATER_BASE)(&api);
    }
    GiveBack(EXT_SOC_BASE, EXT_SOC_SIZE);
    GiveBack(EXT_UPDATER_BASE, EXT_UPDATER_REGION);
    if (!readOk) MessageBox("アップデート", "アップデーターを読めませんでした")();
    else if (R_FAILED(rc)) MessageBox("アップデート", Utils::Format("アップデーターを実行できませんでした (0x%08lX)", (unsigned long)rc))();
    else if (result == EXT_RESULT_HOME) Process::ReturnToHomeMenu();
}

void Shutdown(void) {}   // 何も持ち続けない
} // namespace Updater
} // namespace SW
