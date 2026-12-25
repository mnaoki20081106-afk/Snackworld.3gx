// ミッションの強制終了・全ミッションクリア・ストーリースキップ（詳しくは docs の「ミッションの終了」「クリアの記録」「日記」）
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"

namespace SW {
using namespace CTRPluginFramework;
namespace {
template <typename T> inline T &At(u32 a) { return *reinterpret_cast<T *>(a); }

// *(*(slot) + 0x10)。まだ無ければ 0
u32 Object(u32 slot) {
    u32 p = 0;
    if (!Process::Read32(slot, p) || p == 0 || !Process::Read32(p + 0x10, p))
        return 0;
    return p;
}
constexpr u32 kFlagSlot = 0x00804CF0, kQuestSlot = 0x00804FD8, kSaveSlot = 0x00804D00, kScreenSlot = 0x00804CB0;

bool SetBits8(u32 addr, u8 bits) {
    u8 v = 0;
    return Process::Read8(addr, v) && Process::Write8(addr, v | bits);
}

// 状態（+0x150）が 0 = 進行中の時だけ
u32 RunningMission(void) {
    const u32 mgr = GetBattleManager();
    u8 state = 0;
    if (mgr != 0 && Process::Read8(mgr + 0x150, state) && state == 0)
        return mgr;
    OSD::Notify("Mission: use it during a mission");
    return 0;
}

// ストーリースキップ。頼む → フィールドの毎フレームで日記を開く → 日記の書き込みの直前にフラグを立てる
//   0x63FBBC（bl 0x3F8EAC、フィールドのボタンの処理）→ 中継 0x792E5C → FieldButton
//   0x4269A4（bl 0x69192C、書き込みの開始）          → 中継 0x792E64 → DiaryWrite
constexpr u32 kFieldSite = 0x0063FBBC, kFieldOrig = MakeBL(0x0063FBBC, 0x003F8EAC), kFieldRelay = 0x00792E5C;
constexpr u32 kWriteSite = 0x004269A4, kWriteOrig = MakeBL(0x004269A4, 0x0069192C), kWriteRelay = 0x00792E64;
constexpr u32 kDiaryScreen = 0x83E;     // SaveLoadMenu（0x83E〜0x841）の最初
constexpr u32 kGameClear = 0x176F56BB;  // フラグ「ストーリーをクリア済み」

volatile bool sOpenDiary = false, sStoryClear = false;
volatile int  sStoryDone = 0;

// 0 = 画面を開いた。メインメニューの開き方（0x63FC80〜）と同じ
u32 FieldButton(u32 ctx) {
    const u32 screen = At<u32>(kScreenSlot);
    if (sOpenDiary && screen != 0) {
        u32 params[12] = {kDiaryScreen};
        if (reinterpret_cast<u32 (*)(u32, u32 *)>(0x00474850)(screen, params) != 0) {
            sOpenDiary = false;
            const u32 flags = At<u32>(At<u32>(ctx + 0xC));
            if (flags != 0)
                At<u32>(flags) |= 0x40;
            return 0;
        }
    }
    return reinterpret_cast<u32 (*)(u32)>(0x003F8EAC)(ctx);
}

u32 DiaryWrite(u32 system, u32 arg) {
    if (sStoryClear) {
        const u32 save = At<u32>(At<u32>(kSaveSlot) + 0x10);
        const u32 flags = At<u32>(kFlagSlot) ? At<u32>(At<u32>(kFlagSlot) + 0x10) : 0;
        if (flags != 0 && At<u8>(save + 0x162) == 0) {      // 0 = 日記の書き込み（1〜3 はその他の記録）
            for (u32 i = 0; i < 3; i++)
                At<u32>(flags + 0xF8 + i * 4) = 0xFFFFFFFF;
            reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(kGameClear, 3, 1);
            sStoryClear = false;
            sStoryDone = 1;
        }
    }
    return reinterpret_cast<u32 (*)(u32, u32)>(0x0069192C)(system, arg);
}

bool InstallDiary(void) {
    static bool done = false;
    if (done)
        return true;
    u32 a = 0, b = 0;
    if (!Process::Read32(kFieldSite, a) || a != kFieldOrig || !Process::Read32(kWriteSite, b) || b != kWriteOrig)
        return false;
    u32 relay[4] = {0xE51FF004, reinterpret_cast<u32>(&FieldButton), 0xE51FF004, reinterpret_cast<u32>(&DiaryWrite)};
    if (!Process::Patch(kFieldRelay, relay, sizeof(relay)))
        return false;
    done = Process::Patch(kWriteSite, MakeBL(kWriteSite, kWriteRelay)) &&
           Process::Patch(kFieldSite, MakeBL(kFieldSite, kFieldRelay));
    return done;
}
} // namespace

// ゲームのクリア（0x4B9064）と、その後の時間切れ（0x4AED08）が書く値
void MissionClear(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    const u32 mgr = RunningMission();
    if (mgr == 0)
        return;
    SetBits8(mgr + 0x28, 0x40);
    SetBits8(mgr + 0x10, 8);
    Process::Write8(mgr + 0x8EDE9, 1);
    Process::Write8(mgr + 0x150, 1);
}

// クリアの印を消してから、ゲームの「あきらめる」（0x4D49E8）と同じ値
void MissionFail(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    const u32 mgr = RunningMission();
    if (mgr == 0)
        return;
    u8 v = 0;
    if (Process::Read8(mgr + 0x28, v))
        Process::Write8(mgr + 0x28, v & ~0x40);
    if (Process::Read8(mgr + 0x10, v))
        Process::Write8(mgr + 0x10, v & ~8);
    Process::Write8(mgr + 0x8EDE9, 0);
    Process::Write8(mgr + 0x152, 1);
    for (u32 i = 0; i < 4; i++)
        Process::Write8(mgr + 0x337C0 + i * 0x2E0 + 0x22C, 4);
    Process::Write8(mgr + 0x150, 4);
}

// クエストの表にある物を全部、「クリア済み」「開放済み」「発生済み」にする（それぞれ 256 ビット）
void AllMissionsClear(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    const u32 flags = Object(kFlagSlot), quests = Object(kQuestSlot);
    u32 table = 0;
    u16 count = 0;
    if (flags == 0 || quests == 0 || !Process::Read32(quests + 0x10, table) || table == 0 ||
        !Process::Read16(quests + 0x1E, count) || count == 0 || count > 1024) {
        OSD::Notify("Missions: load your save first");
        return;
    }
    u32 done = 0;
    for (u32 i = 0; i < count; i++) {
        u32 v = 0;
        if (!Process::Read32(table + i * 0x70 + 0xC, v))
            break;
        const u32 index = (v & 0x0FFFFFFF) >> 20;
        if (index == 0)
            continue;
        for (const u32 kind : {0x1290u, 0x12D0u, 0x12F0u})
            SetBits8(flags + kind + index / 8, 1 << (index % 8));
        done++;
    }
    OSD::Notify(Utils::Format("Missions cleared: %u", done));
}

void StorySkip(MenuEntry *entry) {
    if (!RunOnce(entry))
        return;
    if (Object(kFlagSlot) == 0 || Object(kSaveSlot) == 0 || !InstallDiary()) {
        OSD::Notify("Story: load your save first");
        return;
    }
    sStoryDone = 0;
    sStoryClear = true;
    sOpenDiary = true;
}

void StorySkipTick(void) {
    if (sStoryDone == 0)
        return;
    sStoryDone = 0;
    OSD::Notify("Story cleared");
}
} // namespace SW
