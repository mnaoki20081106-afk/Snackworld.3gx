// ミッションの強制終了・全ミッションクリア・ストーリースキップ（詳しくは docs の「ミッションの終了」「クリアの記録」「ストーリーの段階」）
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
constexpr u32 kFlagSlot = 0x00804CF0, kQuestSlot = 0x00804FD8;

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

// ストーリースキップ。頼む → 次にフィールドを操作できるフレームで、フラグと「次の段階」を書く → ゲームが自分で章を切り替える
//   0x63FBBC（bl 0x3F8EAC、フィールドのボタンの処理）→ 中継 0x792E5C → FieldButton
//   段階 = 章 * 10000 + 番号。今 = +4 / +6、次 = +8 / +0xA（u16 が 2 つ）。違うと 0x63EF7C が切り替えを始める
constexpr u32 kFieldSite = 0x0063FBBC, kFieldOrig = MakeBL(0x0063FBBC, 0x003F8EAC), kFieldRelay = 0x00792E5C;
constexpr u32 kPhaseSlot = 0x00804CE8;
constexpr u32 kGameClear = 0x176F56BB;  // フラグ「ストーリーをクリア済み」
constexpr u32 kAfterStory = 11;         // 第10章がビネガー・カーン、第11章はその後の話

volatile bool sStorySkip = false;
volatile int  sStoryDone = 0;           // 1 = 切り替えを頼んだ

// 第1章〜第10章の話のクエスト（quCCNN00）を、クリア済み・開放済み・発生済みにする
void ClearStoryQuests(u32 flags, u32 quests) {
    char name[] = "qu000000";
    for (u32 chapter = 1; chapter < kAfterStory; chapter++)
        for (u32 n = 1; n <= 30; n++) {
            name[2] = '0' + chapter / 10;
            name[3] = '0' + chapter % 10;
            name[4] = '0' + n / 10;
            name[5] = '0' + n % 10;
            const u32 crc = reinterpret_cast<u32 (*)(const char *)>(0x0013574C)(name);
            const u32 quest = reinterpret_cast<u32 (*)(u32, u32)>(0x006DCDEC)(quests, crc);
            const u32 index = quest ? (At<u32>(quest + 0xC) & 0x0FFFFFFF) >> 20 : 0;
            if (index == 0)
                continue;
            for (const u32 kind : {0x1290u, 0x12D0u, 0x12F0u})
                At<u8>(flags + kind + index / 8) |= 1 << (index % 8);
        }
}

// ゲームのスレッド。フィールドを操作できる間、毎フレーム呼ばれる
u32 FieldButton(u32 ctx) {
    if (sStorySkip) {
        sStorySkip = false;
        const u32 flags = Object(kFlagSlot), quests = Object(kQuestSlot), phase = Object(kPhaseSlot);
        if (flags != 0 && quests != 0 && phase != 0 && At<u16>(phase + 4) < kAfterStory) {
            ClearStoryQuests(flags, quests);
            for (u32 i = 0; i < 3; i++)
                At<u32>(flags + 0xF8 + i * 4) = 0xFFFFFFFF;
            reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(kGameClear, 3, 1);
            At<u16>(phase + 8) = kAfterStory;
            At<u16>(phase + 0xA) = 0;
            sStoryDone = 1;
        }
    }
    return reinterpret_cast<u32 (*)(u32)>(0x003F8EAC)(ctx);
}

bool InstallStory(void) {
    static bool done = false;
    if (done)
        return true;
    u32 a = 0;
    if (!Process::Read32(kFieldSite, a) || a != kFieldOrig)
        return false;
    u32 relay[2] = {0xE51FF004, reinterpret_cast<u32>(&FieldButton)};
    if (!Process::Patch(kFieldRelay, relay, sizeof(relay)))
        return false;
    done = Process::Patch(kFieldSite, MakeBL(kFieldSite, kFieldRelay));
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
    const u32 phase = Object(kPhaseSlot);
    u16 chapter = 0;
    if (Object(kFlagSlot) == 0 || Object(kQuestSlot) == 0 || phase == 0 || !Process::Read16(phase + 4, chapter) || chapter == 0) {
        OSD::Notify("Story: load your save first");
        return;
    }
    if (chapter >= kAfterStory) {
        OSD::Notify(Utils::Format("Story: already in chapter %u", (unsigned)chapter));
        return;
    }
    if (!InstallStory()) {
        OSD::Notify("Story: the game code is different");
        return;
    }
    sStoryDone = 0;
    sStorySkip = true;
}

void StorySkipTick(void) {
    if (sStoryDone == 0)
        return;
    sStoryDone = 0;
    OSD::Notify("Story skipped: write your diary to save");
}
} // namespace SW
