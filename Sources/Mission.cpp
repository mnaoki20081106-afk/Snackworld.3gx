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

// ストーリースキップ。今の段階から第11章の最初まで、ゲームの段階の切り替え（0x644F40）の中で 1 段階ずつ順に進める。
//   段階ごとのスクリプト（PhCmd_<章>_<番号>）は全部ゲーム自身が実行する。前は第11章へ一気に飛ばしていたので動かなかった
//   1) 0x63FBBC（bl 0x3F8EAC、フィールドのボタンの処理）→ FieldButton：頼まれていたら、今の段階を終わらせて「次」を書く
//   2) 0x6451D4（bl 0x4678A8、PhCmd の直後）→ StoryHook → StoryStep：今の段階を終わらせて「次」を書き、切り替えをやり直させる
//   段階 = 章 * 10000 + 番号。今 = +4 / +6、次 = +8 / +0xA（u16 が 2 つ）
constexpr u32 kFieldSite = 0x0063FBBC, kFieldOrig = MakeBL(0x0063FBBC, 0x003F8EAC), kFieldRelay = 0x00792E5C;
constexpr u32 kStepSite = 0x006451D4, kStepOrig = MakeBL(0x006451D4, 0x004678A8), kStepRelay = 0x00792FE0;
constexpr u32 kPhaseSlot = 0x00804CE8, kPhaseTableSlot = 0x00804DE8;
constexpr u32 kGameClear = 0x176F56BB;  // フラグ「ストーリーをクリア済み」
constexpr u32 kAfterStory = 11;         // 第10章がビネガー・カーン、第11章はその後の話
constexpr u32 kMaxSteps = 2000;
constexpr u32 kLogSize = 0x10000;
constexpr const char *kLogFile = "story_log.txt";

enum StoryState : int { S_IDLE = 0, S_ASKED, S_RUNNING, S_DONE, S_FAILED };
volatile int sStory = S_IDLE;
u32   sSteps = 0, sLastChapter = 0, sLastNumber = 0;
bool  sReturning = false;               // 章が無かったので、最後の段階へ戻している
char *sLog = nullptr;                   // うまくいかなかった時に調べるための記録（SD カードに書く）
u32   sLogLen = 0;

void Log(const char *s) {
    while (sLog != nullptr && *s && sLogLen < kLogSize - 1)
        sLog[sLogLen++] = *s++;
}

void LogHex(u32 v, u32 digits) {
    char t[2] = {0, 0};
    while (digits-- > 0) {
        t[0] = "0123456789ABCDEF"[(v >> (digits * 4)) & 0xF];
        Log(t);
    }
}

void LogNumber(u32 v) {
    char t[12];
    u32 n = sizeof(t);
    t[--n] = 0;
    do t[--n] = '0' + v % 10; while ((v /= 10) != 0);
    Log(t + n);
}

inline u32 Crc(const char *s) { return reinterpret_cast<u32 (*)(const char *)>(0x0013574C)(s); }
inline bool Eval(u32 expr) { return reinterpret_cast<u32 (*)(u32)>(0x0045AA6C)(expr) != 0; }

// クエストをクリア済み・開放済み・発生済みにする
bool ClearQuest(u32 flags, u32 quests, u32 crc) {
    const u32 quest = reinterpret_cast<u32 (*)(u32, u32)>(0x006DCDEC)(quests, crc);
    const u32 index = quest ? (At<u32>(quest + 0xC) & 0x0FFFFFFF) >> 20 : 0;
    if (index == 0)
        return false;
    for (const u32 kind : {0x1290u, 0x12D0u, 0x12F0u})
        At<u8>(flags + kind + index / 8) |= 1 << (index % 8);
    return true;
}

// 第1章〜第10章の話のクエスト（quCCNN00）
void ClearStoryQuests(u32 flags, u32 quests) {
    char name[] = "qu000000";
    for (u32 chapter = 1; chapter < kAfterStory; chapter++)
        for (u32 n = 1; n <= 30; n++) {
            name[2] = '0' + chapter / 10;
            name[3] = '0' + chapter % 10;
            name[4] = '0' + n / 10;
            name[5] = '0' + n % 10;
            ClearQuest(flags, quests, Crc(name));
        }
}

inline u32 BE16(const u8 *p) { return p[0] << 8 | p[1]; }
inline u32 BE32(const u8 *p) { return BE16(p) << 16 | BE16(p + 2); }

// 段階が終わる条件（ゲームの式）に出てくるフラグとクエストを、条件に合うように立てる
//   式：00、長さ（LE u16）、中身 + 1 の長さ（BE u16）、語数、命令…。0x32 = 定数、0x35 = 関数（名前の CRC、引数の長さ、語数、引数…）
void Satisfy(u32 flags, u32 quests, u32 expr) {
    const u8 *p = reinterpret_cast<const u8 *>(expr);
    if (p[0] != 0 || BE16(p + 3) < 1)
        return;
    const u8 *const end = p + 5 + BE16(p + 3);
    for (p += 6; p < end;) {
        const u8 op = *p;
        if (op == 0x28) {
            const u32 len = BE16(p + 1);
            p += len == 0 || p[3] == 0 ? 4 : len + 3;
        } else if (op == 0x35) {
            const u32 func = BE32(p + 1), len = p + 7 < end ? BE16(p + 5) : 0;
            const u8 *const arg = p + 8;
            p = p + 5 >= end ? end : len == 0 || p[7] == 0 ? p + 8 : p + 7 + len;
            if (p < arg + 5 || (arg[0] != 0x32 && arg[0] != 0x34))
                continue;
            u32 want = 1;           // 「== 0」などなら立てない
            if (p + 5 < end && (p[0] == 0x32 || p[0] == 0x34)) {
                const u32 v = BE32(p + 1);
                switch (p[5]) {
                case 0x78: want = v; break;
                case 0x79: want = v == 0; break;
                case 0x6E: case 0x6F: want = 0; break;
                case 0x71: want = v; break;
                default: break;
                }
            }
            if (want == 0)
                continue;
            const u32 id = BE32(arg + 1);
            if (func == 0x2A3D4543)       // GetGlobalBitFlag
                reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(id, 3, 1);
            else if (func == 0x44638AD8)  // GetGlobalQuestClearFlagCRC
                ClearQuest(flags, quests, id);
        } else
            p += op == 0x32 || op == 0x33 || op == 0x34 ? 5 : 1;
    }
}

// 今の段階を終わらせて「次」を書く。今の段階が一覧に無ければ false
bool NextPhase(void) {
    const u32 flags = Object(kFlagSlot), quests = Object(kQuestSlot), phase = Object(kPhaseSlot), table = Object(kPhaseTableSlot);
    if (flags == 0 || quests == 0 || phase == 0 || table == 0)
        return false;
    const u32 chapter = At<u16>(phase + 4), number = At<u16>(phase + 6), rows = At<u32>(table + 0xC);
    const s32 count = At<s16>(table + 0x1A);
    for (s32 i = 0; rows != 0 && i < count; i++) {
        const u32 row = rows + i * 0x10;
        if (At<u16>(row) != chapter || At<u16>(row + 2) != number)
            continue;
        LogNumber(chapter);
        Log("-");
        LogNumber(number);
        const u32 expr = At<u32>(row + 8);
        if (expr == 0)
            Log(" none");
        else {
            const bool before = Eval(expr);
            if (!before)
                Satisfy(flags, quests, expr);
            Log(before ? " ok" : Eval(expr) ? " set" : " forced");
            Log(" ");
            const u8 *p = reinterpret_cast<const u8 *>(expr);
            for (u32 k = 0, n = 5 + BE16(p + 3); k < n && k < 96; k++)
                LogHex(p[k], 2);
        }
        Log("\n");
        if (i + 1 < count) {
            At<u16>(phase + 8) = At<u16>(row + 0x10);
            At<u16>(phase + 0xA) = At<u16>(row + 0x12);
        } else {
            At<u16>(phase + 8) = chapter + 1;
            At<u16>(phase + 0xA) = 0;
        }
        sLastChapter = chapter;
        sLastNumber = number;
        if (At<u16>(phase + 8) >= kAfterStory)
            reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(kGameClear, 3, 1);
        return true;
    }
    return false;
}

// ゲームのスレッド。今 = 次 になって PhCmd が終わった直後。true = 切り替えをもう一度（state+4 = 0 章を読む / 2 同じ章）
extern "C" bool __attribute__((used)) StoryStep(u32 state) {
    reinterpret_cast<void (*)(void)>(0x004678A8)();
    if (sStory != S_RUNNING)
        return false;
    const u32 phase = Object(kPhaseSlot);
    const u32 chapter = At<u16>(phase + 4);
    bool more = false;
    if (!sReturning && ++sSteps < kMaxSteps) {
        if (At<u16>(phase + 6) == 0) {       // 番号が一覧の先頭に直っていない = その章は無い。最後にあった段階へ戻す
            Log("no chapter\n");
            At<u16>(phase + 8) = sLastChapter;
            At<u16>(phase + 0xA) = sLastNumber;
            sReturning = more = true;
        } else if (chapter < kAfterStory)
            more = NextPhase();
    }
    if (more) {
        At<u8>(state + 4) = At<u16>(phase + 8) == chapter ? 2 : 0;
        return true;
    }
    reinterpret_cast<void (*)(void)>(0x00466218)();   // 条件に合うクエストを開放する
    Log("end ");
    LogNumber(chapter);
    Log("-");
    LogNumber(At<u16>(phase + 6));
    Log("\n");
    sStory = !sReturning && chapter >= kAfterStory ? S_DONE : S_FAILED;
    return false;
}

extern "C" void __attribute__((naked)) StoryHook(void) {
    __asm__ volatile("push  {r4, lr}\n"
                     "mov   r0, r4\n"
                     "bl    StoryStep\n"
                     "pop   {r4, lr}\n"
                     "cmp   r0, #0\n"
                     "bxeq  lr\n"
                     "ldr   pc, =0x00645284\n"   // このフレームは終わり。次のフレームで state+4 から続く
                     ".ltorg\n");
}

// ゲームのスレッド。フィールドを操作できる間、毎フレーム呼ばれる
u32 FieldButton(u32 ctx) {
    if (TownFieldStep())                // 街ダンジョン化（Town.cpp）
        return 0;
    if (sStory == S_ASKED) {
        const u32 flags = Object(kFlagSlot), quests = Object(kQuestSlot);
        sSteps = sLastChapter = sLastNumber = 0;
        sReturning = false;
        if (flags != 0 && quests != 0) {
            ClearStoryQuests(flags, quests);
            sStory = NextPhase() ? S_RUNNING : S_FAILED;
        } else
            sStory = S_FAILED;
    }
    return reinterpret_cast<u32 (*)(u32)>(0x003F8EAC)(ctx);
}

bool InstallHook(u32 site, u32 orig, u32 relay, u32 target) {
    u32 a = 0;
    if (!Process::Read32(site, a))
        return false;
    if (a == MakeBL(site, relay))
        return true;
    u32 code[2] = {0xE51FF004, target};   // ldr pc, [pc, #-4]
    return a == orig && Process::Patch(relay, code, sizeof(code)) && Process::Patch(site, MakeBL(site, relay));
}

bool InstallStory(void) {
    return InstallHook(kStepSite, kStepOrig, kStepRelay, reinterpret_cast<u32>(&StoryHook)) &&
           InstallFieldHook();
}
} // namespace

bool InstallFieldHook(void) {
    return InstallHook(kFieldSite, kFieldOrig, kFieldRelay, reinterpret_cast<u32>(&FieldButton));
}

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
    if (sStory != S_IDLE)
        return;
    if (sLog == nullptr)
        sLog = new char[kLogSize];
    sLogLen = 0;
    sStory = S_ASKED;
    OSD::Notify("Story skip: wait in town, do not touch");
}

void StorySkipTick(void) {
    if (sStory != S_DONE && sStory != S_FAILED)
        return;
    const bool ok = sStory == S_DONE;
    if (sLog != nullptr) {
        File f;
        if (File::Open(f, kLogFile, File::RWC | File::TRUNCATE) == 0)
            f.Write(sLog, sLogLen);
        delete[] sLog;
        sLog = nullptr;
    }
    sStory = S_IDLE;
    OSD::Notify(ok ? "Story skipped: write your diary to save" : "Story skip stopped: see story_log.txt");
}
} // namespace SW
