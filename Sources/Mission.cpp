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

// ストーリースキップ。話が全部終わった状態（第11章の最後と、DLC の話 2 つ）を 1 回で書き、すぐセーブの画面を開く。
//   段階を 1 つずつ進める方式は、途中のイベントやムービーが流れるのでやめた。段階のスクリプト（PhCmd_*）がセーブに残すのは
//   フラグだけ（ほかは立ち位置と地図の移動）なので、イベントのスクリプトの分と一緒に StoryTable.inc にある
//   1) 0x63FBBC（bl 0x3F8EAC、フィールドのボタンの処理）→ FieldButton：全部書いて、画面 0x840 を開く
//      （ゲームの SaveRun = 章の終わりのセーブと同じ画面。開き方は命令 13630 = 0x5102F0 と同じ）
//   2) 画面が閉じてフィールドに戻ったら、今の段階だけ前の値にする → ゲームが切り替え（0x644F40）で第11章のファイルを読む
//   3) 0x6451D4（bl 0x4678A8、PhCmd の直後）→ StoryHook：町へ移動させる
//   段階 = 章 * 10000 + 番号。今 = +4 / +6、次 = +8 / +0xA（u16 が 2 つ）。DLC は段階ではなく、進み具合の番号で進む
constexpr u32 kFieldSite = 0x0063FBBC, kFieldOrig = MakeBL(0x0063FBBC, 0x003F8EAC), kFieldRelay = 0x00792E5C;
constexpr u32 kStepSite = 0x006451D4, kStepOrig = MakeBL(0x006451D4, 0x004678A8), kStepRelay = 0x00792FE0;
constexpr u32 kPhaseSlot = 0x00804CE8, kScreenSlot = 0x00804CB0;
constexpr u32 kGameClear = 0x176F56BB;                      // フラグ「ストーリーをクリア済み」
constexpr u32 kLastChapter = 11, kLastPhase = 11 | 100 << 16;   // 11-100 = 話の最後の段階（ここから先へは進まない）
constexpr u32 kSaveScreen = 0x840;
// quCCNN00（CC = 01〜13、NN = 01〜）は、話で必ずやるクエストと、町の人から頼まれるクエスト。いちばん多い章で 15 個。
// ライセンス試験など（qu31〜qu52）は入れない
constexpr u32 kChapters = 13, kChapterQuests = 15;

enum StoryState : int { S_IDLE = 0, S_ASKED, S_OPEN, S_SAVING, S_MOVING, S_DONE, S_FAILED };
volatile int sStory = S_IDLE;
volatile bool sWritten = false;         // 書き終わった（知らせる用）
u32 sOldPhase = 0;                      // 始める前の段階
u32 sDlc = 0;                           // 入れた DLC（bit0 = 1 つ目、bit1 = 2 つ目）
u32 sNotGiven = 0;                      // いっぱいで渡せなかった数

inline u32 Crc(const char *s) { return reinterpret_cast<u32 (*)(const char *)>(0x0013574C)(s); }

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

// 第 chapter 章の最初の count 個のクエスト（quCCNN00）
void ClearChapterQuests(u32 flags, u32 quests, u32 chapter, u32 count) {
    char name[] = "qu000000";
    name[2] = '0' + chapter / 10;
    name[3] = '0' + chapter % 10;
    for (u32 n = 1; n <= count; n++) {
        name[4] = '0' + n / 10;
        name[5] = '0' + n % 10;
        ClearQuest(flags, quests, Crc(name));
    }
}

enum StoryOp : u8 { kFlag, kFlag6, kItem, kSnack };   // kSnack + 0〜3 = 仲間の色の番号
struct StoryRow { u8 chapter, op; u32 id; };
const StoryRow kStoryTable[] = {
#include "StoryTable.inc"
};

// ムービーの一覧（movie_app_2.00.31.cfg.bin）のうち、ボスの登場ムービー。どれも「登場イベント ev60_* を見た」フラグで開く。
// 話のムービーと魔王デミグラス（0x6B1A8006）の分は StoryTable.inc にある。章 = 12 / 13 は DLC のボス
struct MovieFlag { u8 chapter; u32 id; };
const MovieFlag kMovieFlags[] = {
    {0, 0xC355F6D4}, {0, 0xBE220291}, {0, 0xC113488D}, {0, 0xBC64BCC8}, {0, 0xC0D122BA},
    {0, 0xBDA6D6FF}, {0, 0xC45C5E08}, {0, 0xB92BAA4D}, {0, 0x7CE0396D}, {0, 0x0197CD28},
    {0, 0xC7D88A66}, {0, 0xBAAF7E23}, {0, 0x786D45DF}, {0, 0x051AB19A}, {0, 0x2E37E259},
    {0, 0x372CD318}, {0, 0x695C3E5F}, {0, 0x142BCA1A}, {0, 0xCD46A76C}, {12, 0xB0315329},
    {12, 0x7F64ED03}, {12, 0x02131946}, {12, 0xCC84CD5B}, {12, 0xB1F3391E}, {12, 0x6AD8EA31},
    {13, 0x17AF1E74}, {13, 0x75FAC009}, {13, 0x088D344C}, {13, 0x6F97FCB4}, {13, 0x12E008F1},
    {13, 0x166D7443},
};

inline void SetFlag(u32 id) { reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(id, 3, 1); }
inline void SetByteFlag(u32 id, u32 v) { reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0C94)(id, 1, v); }

// 話が全部終わった状態を書く。もう入っている物はそのまま。ゲームのスレッド
bool ApplyStory(void) {
    const u32 flags = Object(kFlagSlot), quests = Object(kQuestSlot), phase = Object(kPhaseSlot);
    if (flags == 0 || quests == 0 || phase == 0)
        return false;
    sDlc = reinterpret_cast<u32 (*)(void)>(0x003F0B84)();   // 持っている DLC
    sNotGiven = 0;
    const auto have = [](u32 chapter) { return chapter <= kLastChapter || (sDlc & (1u << (chapter - kLastChapter - 1))) != 0; };
    for (const StoryRow &r : kStoryTable) {
        if (!have(r.chapter))
            continue;
        switch (r.op) {
        case kFlag:  SetFlag(r.id); break;
        case kFlag6: reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0DAC)(r.id, 3, 1); break;
        case kItem:  sNotGiven += !StoryGiveItem(r.id); break;
        default:     sNotGiven += !StoryGiveSnack(r.id, r.op - kSnack); break;
        }
    }
    for (const MovieFlag &m : kMovieFlags)
        if (have(m.chapter))
            SetFlag(m.id);
    SetFlag(kGameClear);
    reinterpret_cast<void (*)(u32, u32, u32)>(0x003F0804)(0x5D22A722, 3, 0);
    for (u32 c = 1; c <= kChapters; c++)
        if (have(c))
            ClearChapterQuests(flags, quests, c, kChapterQuests);
    if (sDlc & 1) {
        SetByteFlag(0x9DF9D322, 4);
        reinterpret_cast<u32 (*)(u32)>(0x0045ECCC)(1);   // スクリプトの 15227
    }
    if (sDlc & 2) {
        SetByteFlag(0x406F0AA7, 7);
        reinterpret_cast<u32 (*)(u32)>(0x0045ECCC)(2);
    }
    sOldPhase = At<u32>(phase + 4);
    At<u32>(phase + 4) = At<u32>(phase + 8) = kLastPhase;
    reinterpret_cast<void (*)(void)>(0x00466218)();      // 条件に合うクエストの開放
    reinterpret_cast<void (*)(void)>(0x00466878)();      // と発生
    return true;
}

// DLC 2 の最後のイベントの 13609('m101i01', 0, -2, -40, 0, 1) と同じ移動の要求
void JumpToTown(void) {
    u32 info[0x12];
    for (volatile u32 *p = info; p != info + 0x12; p++)   // memset（libc）を使わない
        *p = 0;
    info[0] = reinterpret_cast<u32 (*)(u32)>(0x0045B0C8)(Crc("m101i01"));
    info[3] = 0xC0000000;       // y = -2
    info[4] = 0xC2200000;       // z = -40
    info[7] = 0xFFFFFFFF;
    const u32 obj = At<u32>(kScreenSlot);
    if (info[0] != 0 && obj != 0)
        reinterpret_cast<u32 (*)(u32, u32 *, u32, u32)>(0x00473FF0)(obj, info, 1, 0);
}

// ゲームのスレッド。段階の切り替えで PhCmd が終わった直後
void StoryHook(void) {
    reinterpret_cast<void (*)(void)>(0x004678A8)();
    if (sStory != S_MOVING)
        return;
    JumpToTown();
    sStory = S_DONE;
}

// 画面を頼む。前の頼みが残っていたら false（次のフレームでもう一度）
bool OpenSave(u32 ctx) {
    const u32 screen = At<u32>(kScreenSlot);
    u32 params[12];
    for (volatile u32 *p = params; p != params + 12; p++)
        *p = 0;
    params[0] = kSaveScreen;
    if (screen == 0 || reinterpret_cast<u32 (*)(u32, u32 *)>(0x00474850)(screen, params) == 0)
        return false;
    const u32 flags = At<u32>(At<u32>(ctx + 0xC));      // 0x3F8EAC がメニューを開く時と同じ
    if (flags != 0)
        At<u32>(flags) |= 0x40;
    return true;
}

// 画面が閉じてフィールドに戻った。今 ≠ 次 にすると、ゲームが次のフレームで切り替える
void ReturnToField(void) {
    const u32 phase = Object(kPhaseSlot);
    if (phase == 0 || At<u32>(phase + 4) != kLastPhase || At<u32>(phase + 8) != kLastPhase) {
        sStory = S_DONE;        // 別のデータになっている。触らない
        return;
    }
    At<u32>(phase + 4) = sOldPhase != kLastPhase ? sOldPhase : (11 | 90 << 16);
    sStory = S_MOVING;
}

// ゲームのスレッド。フィールドを操作できる間、毎フレーム呼ばれる
u32 FieldButton(u32 ctx) {
    if (TownFieldStep(ctx))             // 街ダンジョン化（Town.cpp）
        return 0;
    if (sStory == S_ASKED) {
        if (ApplyStory()) {
            sWritten = true;
            sStory = S_OPEN;
        } else
            sStory = S_FAILED;
    }
    if (sStory == S_OPEN) {
        if (OpenSave(ctx)) {
            sStory = S_SAVING;
            return 0;
        }
    } else if (sStory == S_SAVING) {
        const u32 screen = At<u32>(kScreenSlot), asked = screen ? At<u32>(screen + 0x58) : 0;
        if (asked != 1 && asked != 2)
            ReturnToField();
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

// 始められない時は理由。始められるなら nullptr（フックも入れる）
const char *StoryNotReady(void) {
    const u32 phase = Object(kPhaseSlot);
    u16 chapter = 0;
    if (Object(kFlagSlot) == 0 || Object(kQuestSlot) == 0 || phase == 0 || !Process::Read16(phase + 4, chapter) || chapter == 0)
        return "セーブを読み込んでから使ってください";
    if (sStory != S_IDLE)
        return "もう実行中です。\nメニューを閉じて、町で待ってください";
    return InstallStory() ? nullptr : "ゲームのコードが想定と違うので使えません";
}

static bool StoryHas(const StoryRow &r) {
    return r.chapter <= kLastChapter ||
           (reinterpret_cast<u32 (*)(void)>(0x003F0B84)() & (1u << (r.chapter - kLastChapter - 1))) != 0;
}

// 話でもらう物なら、もらう時の色の番号（仲間のほかは 0）。違えば -1
int StoryVariant(u32 id) {
    for (const StoryRow &r : kStoryTable)
        if (r.op >= kItem && r.id == id && StoryHas(r))
            return r.op > kSnack ? r.op - kSnack : 0;
    return -1;
}

// 下の 2 つはメニューから（ゲームが止まっている間）呼ぶ。
// 持ち物の上限（0x6E5268）を上げるフラグだけ、全部入手より先に立てる
void StoryRaiseLimits(void) {
    for (const StoryRow &r : kStoryTable)
        if (r.op == kFlag && (r.id == 0xB1602EAD || r.id == 0x28697F17) && StoryHas(r))
            SetFlag(r.id);
}

// 話でもらう物で、まだ無い物を渡す。渡せなかった数。
// スナペディアより先: 入手の記録が付くと StoryGiveItem が渡さなくなる
u32 StoryGiveAll(void) {
    u32 left = 0;
    for (const StoryRow &r : kStoryTable)
        if (r.op >= kItem && StoryHas(r))
            left += r.op == kItem ? !StoryGiveItem(r.id) : !StoryGiveSnack(r.id, r.op - kSnack);
    return left;
}

void StoryStart(void) { sStory = S_ASKED; }

void StorySkipTick(void) {
    if (sWritten) {
        sWritten = false;
        OSD::Notify("Story skipped: choose Yes to save");
        if (sDlc != 3)
            OSD::Notify(sDlc == 0 ? "DLC stories: 0/2 (DLC not found)" : "DLC stories: 1/2 (other DLC not found)");
        if (sNotGiven != 0)
            OSD::Notify(Utils::Format("Bag full: %u items not given", (unsigned)sNotGiven));
    }
    if (sStory == S_FAILED)
        OSD::Notify("Story skip: load your save first");
    if (sStory == S_DONE || sStory == S_FAILED)
        sStory = S_IDLE;
}
} // namespace SW
