// C++20 / Sources/CtrpfData.cpp / CTRPF 3gx (libctrpf 0.7.4) / Snack World
#include "CtrpfData.hpp"
#include "ThemeColors.hpp"

#include <3ds.h>
#include <CTRPluginFramework.hpp>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" char __start__[];      // 3gx.ld: 先頭のコード
extern "C" char __text_end__[];   // 3gx.ld: .text の終わり

namespace SW {
namespace CtrpfData {
using namespace CTRPluginFramework;

namespace {

constexpr const char *kDataFile = "CTRPFData.bin";
constexpr const char *kAbortLog = "abort_log.txt";

// libctrpf 0.7.4 Preferences::HeaderV11（SETTINGS_VERSION11）と同じ並び
struct __attribute__((packed)) Header {
    u8  sig[8];
    u32 version;
    u32 pluginVersion;
    u64 size;
    u64 flags;
    u32 hotkeys;
    u64 lcdbacklights;
    u32 enabledCheatsCount;
    u64 enabledCheatsOffset;
    u32 favoritesCount;
    u64 favoritesOffset;
    u32 hotkeysCount;
    u64 hotkeysOffset;
    u32 reserved[100];
};
static_assert(sizeof(Header) == 480, "CTRPF 0.7.4 settings header");

constexpr u8  kSig[8] = {'C', 'T', 'R', 'P', 'F', 0, 0, 0};
constexpr u32 kSettingsVersion = SYSTEM_VERSION(1, 1, 0);

// abort の中では new が失敗している可能性があるので、バッファは全部 static
Header   sHeader;
char     sLog[1536];
volatile bool sInAbort = false;

void WriteAbortLog() {
    u32 *sp;
    asm volatile("mov %0, sp" : "=r"(sp));
    const u32 lo = reinterpret_cast<u32>(__start__), hi = reinterpret_cast<u32>(__text_end__);
    int n = std::snprintf(sLog, sizeof(sLog), "abort  build=%s  sp=%08lX  text=%08lX-%08lX\n", PLUGIN_VERSION,
                          (unsigned long)reinterpret_cast<u32>(sp), (unsigned long)lo, (unsigned long)hi);
    // スタックを上に向かって見て、プラグインのコード範囲に入る値（戻り先の候補）だけ書く
    for (u32 i = 0; i < 256 && n > 0 && n < (int)sizeof(sLog) - 12; ++i) {
        const u32 addr = reinterpret_cast<u32>(sp + i);
        if ((addr & 0xFFF) == 0 && !Process::CheckAddress(addr, MEMPERM_READ)) break;   // 次のページが読めない
        const u32 v = sp[i];
        if (v >= lo && v < hi) n += std::snprintf(sLog + n, sizeof(sLog) - n, "%08lX\n", (unsigned long)v);
    }
    File f;
    if (n > 0 && File::Open(f, kAbortLog, File::RWC | File::TRUNCATE) == 0) {
        f.Write(sLog, (u32)n);
        f.Flush();
        f.Close();
    }
}

// 前回 ON のエントリだけ消す。中身の並びは変えず、件数を 0 にするだけ（CTRPF は件数 0 なら読まない）
void ClearSavedEnabledEntries() {
    File f;
    if (File::Open(f, kDataFile, File::READ | File::WRITE) != 0) return;
    if (f.GetSize() >= sizeof(Header) && f.Read(&sHeader, sizeof(Header)) == 0 &&
        std::memcmp(sHeader.sig, kSig, sizeof(kSig)) == 0 && sHeader.version == kSettingsVersion &&
        sHeader.enabledCheatsCount != 0) {
        sHeader.enabledCheatsCount = 0;
        sHeader.enabledCheatsOffset = 0;
        f.Rewind();
        f.Write(&sHeader, sizeof(Header));
        f.Flush();
    }
    f.Close();
}

void OnAbort() {
    if (sInAbort) return;   // 書き込み中にもう一度 abort したら何もしない
    sInAbort = true;
    ClearSavedEnabledEntries();
    WriteAbortLog();
}

constexpr const char *kLayoutFile = "menu_layout.bin";
constexpr u32 kKeyDefaults = 1;   // 1: エディターが ZR + ZL

u32 Fnv(u32 h, const std::string &s) {
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return (h ^ 0xFF) * 16777619u;   // 区切り
}

// 色の印（0x1B と 3 バイト、0x18）と SetEntrySuffix の " (値)" は、設定で変わるので外す
std::string BaseName(const std::string &name) {
    std::string n;
    for (size_t i = 0; i < name.size(); i++) {
        if (name[i] == 0x1B) i += 3;
        else if (name[i] != 0x18) n += name[i];
    }
    const size_t p = n.rfind(" (");
    return p != std::string::npos && !n.empty() && n.back() == ')' ? n.substr(0, p) : n;
}

u32 HashFolder(u32 h, const std::vector<MenuFolder *> &folders, const std::vector<MenuEntry *> &entries) {
    for (MenuEntry *e : entries) h = Fnv(h, "E" + BaseName(e->Name()));
    for (MenuFolder *f : folders) {
        if (f->Name() == kThemeFolder) continue;   // 一番最後に作るので、ほかのエントリの番号は動かない
        h = Fnv(h, "F" + f->Name());
        h = HashFolder(h, f->GetFolderList(), f->GetEntryList());
        h = Fnv(h, "/");
    }
    return h;
}

} // namespace

void InstallAbortGuard() { System::OnAbort = OnAbort; }

// 「エディター」のキーの既定を L + Y から ZR + ZL に変えた時の、1 回だけの直し。CTRPF はメニューを閉じるたびに
// 全部のホットキーを保存するので、前の既定が残っていると新しい既定が効かない。自分で変えたキーには触らない。
// 保存の形: { u32 番号, u32 個数, u32 キー[個数] } の並び。並びの指紋が同じ時だけ呼ぶので、エディターは最後の 1 件
void MoveOldEditorKey() {
    File f;
    if (File::Open(f, kDataFile, File::READ | File::WRITE) != 0) return;
    if (f.GetSize() >= sizeof(Header) && f.Read(&sHeader, sizeof(Header)) == 0 &&
        std::memcmp(sHeader.sig, kSig, sizeof(kSig)) == 0 && sHeader.version == kSettingsVersion && sHeader.hotkeysCount != 0) {
        u64 at = sHeader.hotkeysOffset;
        u32 rec[3] = {0, 0, 0};
        bool ok = true;
        for (u32 i = 0; ok && i < sHeader.hotkeysCount; ++i) {
            if (i) at += 8 + 4 * (u64)rec[1];
            ok = at + sizeof(rec) <= f.GetSize() && f.Seek((s64)at, File::SET) == 0 && f.Read(rec, sizeof(rec)) == 0 && rec[1] <= 16;
        }
        if (ok && rec[1] == 1 && rec[2] == (u32)(Key::L | Key::Y)) {
            rec[2] = Key::ZR | Key::ZL;
            if (f.Seek((s64)at, File::SET) == 0) { f.Write(rec, sizeof(rec)); f.Flush(); }
        }
    }
    f.Close();
}

void ForgetIfMenuChanged(const PluginMenu &menu) {
    const u32 now = HashFolder(2166136261u, menu.GetFolderList(), menu.GetEntryList());
    u32 prev[2] = {0, 0};     // 並びの指紋、キーの既定の版（v1.0.158 までのファイルは指紋だけ）
    bool had = false;
    File lf;
    if (File::Open(lf, kLayoutFile, File::READ) == 0) {
        const u32 size = (u32)lf.GetSize();
        had = (size == sizeof(u32) || size == sizeof(prev)) && lf.Read(prev, size) == 0;
        lf.Close();
    }
    const bool same = had && prev[0] == now;
    if (same && prev[1] == kKeyDefaults) return;

    File f;
    if (same) MoveOldEditorKey();
    else if (File::Open(f, kDataFile, File::READ | File::WRITE) == 0) {
        if (f.GetSize() >= sizeof(Header) && f.Read(&sHeader, sizeof(Header)) == 0 &&
            std::memcmp(sHeader.sig, kSig, sizeof(kSig)) == 0 && sHeader.version == kSettingsVersion) {
            sHeader.enabledCheatsCount = 0;
            sHeader.enabledCheatsOffset = 0;
            sHeader.favoritesCount = 0;
            sHeader.favoritesOffset = 0;
            sHeader.hotkeysCount = 0;
            sHeader.hotkeysOffset = 0;
            f.Rewind();
            f.Write(&sHeader, sizeof(Header));
            f.Flush();
        }
        f.Close();
    }
    if (File::Open(lf, kLayoutFile, File::RWC | File::TRUNCATE) == 0) {
        const u32 rec[2] = {now, kKeyDefaults};
        lf.Write(rec, sizeof(rec));
        lf.Flush();
        lf.Close();
    }
}

} // namespace CtrpfData
} // namespace SW
