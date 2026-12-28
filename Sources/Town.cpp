// C++20 / Town.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — 街ダンジョン化
//   街の段階（7 = 自由に動ける）から、ダンジョンの段階（0xC、始まり 0x64094C）へ直接移る。
//   街の場面とマップは残ったまま、上に戦闘の場面が重なるので、移動・読み込み画面・暗転・出撃の演出を通らない。
//   街には敵の置き場所が無いので、戦闘の毎フレームの処理（0x4E1BE8 の直前）で自分のまわりの床に敵を足す。
//   詳しくは docs の「街ダンジョン化」
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include <algorithm>
#include <cmath>

using namespace CTRPluginFramework;

extern "C" void sw_town_spawn();
extern "C" void sw_town_chara();
extern "C" void sw_town_body();
extern "C" volatile u32 sw_spawn_count;
extern "C" volatile u32 sw_spawn_ids[];

namespace SW {
namespace {
template <typename T> inline T &At(u32 a) { return *reinterpret_cast<T *>(a); }
template <typename R = u32, typename... A> inline R Call(u32 f, A... a) { return reinterpret_cast<R (*)(A...)>(f)(a...); }
inline u32 Object(u32 slot) { const u32 p = At<u32>(slot); return p ? At<u32>(p + 0x10) : 0; }   // ゲームのスレッド用

constexpr u32 kSpawnSite = 0x004E1BE8, kSpawnRelay = 0x00792FF0;
CodePatch sRelay(kSpawnRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_town_spawn)});   // OFF でも残す
CodePatch sSpawn(kSpawnSite, {MakeBL(kSpawnSite, kSpawnRelay)});
// 段階 7 の毎フレームの処理の出口（mov r0, #0）と、段階 0xC の始まり（bl 0x6BB5F0）
u32 LeaveField();
u32 EnterDungeon(u32 app, u32 scene);
constexpr u32 kLeaveSite = 0x0064026C, kLeaveRelay = 0x00792FF8, kEnterSite = 0x0064096C, kEnterRelay = 0x007925F0;
CodePatch sLeaveRelay(kLeaveRelay, {0xE51FF004, reinterpret_cast<u32>(&LeaveField)});      // 中継は OFF でも残す
CodePatch sEnterRelay(kEnterRelay, {0xE51FF004, reinterpret_cast<u32>(&EnterDungeon)});
CodePatch sLeave(kLeaveSite, {MakeBL(kLeaveSite, kLeaveRelay)});
CodePatch sEnter(kEnterSite, {MakeBL(kEnterSite, kEnterRelay)});
// 自分のキャラと移動の体を消す処理の入口（TownSpawn.s）
constexpr u32 kCharaSite = 0x0065CE64, kCharaRelay = 0x007925F8, kBodySite = 0x00685168, kBodyRelay = 0x00792598;
CodePatch sCharaRelay(kCharaRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_town_chara)});   // 中継は OFF でも残す
CodePatch sBodyRelay(kBodyRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_town_body)});
CodePatch sChara(kCharaSite, {MakeB(kCharaSite, kCharaRelay)});
CodePatch sBody(kBodySite, {MakeB(kBodySite, kBodyRelay)});
CodePatch sNoSteal(0x00426F9C, {0xE320F000});     // 街の動きの部品が、同じ番号のキャラ（自分など）の移動の体を書き換えない
CodePatch sNoTables(0x004980E8, {0xE320F000});    // 置き場所の表が無いマップでも準備を進める（位置はマップの記録の +0x15C）
CodePatch sNoEvent1(0x0064B704, {0xE3A00000});    // クエストの開始のイベント（0x2E、0x30、0x2F）を流さない
CodePatch sNoEvent2(0x0064BBC0, {0xE3A00000});
CodePatch sNoEvent3(0x0054CE18, {0xE3A00000});
CodePatch sNoTitle(0x0054CCC8, {0xE320F000});     // 開始の表示を出さない
CodePatch sNoWait(0x0054CDD0, {0xE320F000});      // 開始の演出の終わりを待たずに操作できるようにする
CodePatch *const kRelays[] = {&sRelay, &sLeaveRelay, &sEnterRelay, &sCharaRelay, &sBodyRelay};
CodePatch *const kPatches[] = {&sSpawn, &sLeave, &sEnter, &sNoTables, &sNoEvent1, &sNoEvent2, &sNoEvent3, &sNoTitle, &sNoWait, &sChara, &sBody, &sNoSteal};

bool ApplyAll() {
    for (CodePatch *patch : kRelays)
        if (!patch->IsApplied() && !patch->Apply())
            return false;
    for (CodePatch *patch : kPatches)
        if (!patch->Apply())
            return false;
    return true;
}
void RestoreAll() {
    for (CodePatch *patch : kPatches)
        patch->Restore();
}

enum TownState : int { T_OFF = 0, T_ASKED, T_STARTING, T_RUNNING, T_ENDING };
volatile int  sTown = T_OFF;
volatile bool sRefused = false;        // ゲームのスレッドが始められなかった
volatile bool sResetQuest = false;     // 始まらなかったので、選んだクエストを外す
volatile bool sLeaving = false;        // 街の段階を、このフレームで終わらせる
volatile bool sClearTown = false;      // 戦闘の場面を作る前に、街の人や物を片付ける
volatile u32  sPoolCount = 0;
volatile u32  sKept = 0, sShared = 0;  // 止めた消去の呼び出し元 / 自分と同じ物を使っている敵（番号 + 1。キャラなら + 0x100）。次に起きた時の手がかり
MenuEntry    *sEntry = nullptr;
u32           sFrames = 0, sGone = 0;

constexpr u32 kPool = 4, kAlive = 6, kEvery = 40, kSlots = 72;
constexpr u32 kName = 0x7357A000;      // 足した枠の名前（+ 枠の番号）
u32 sPool[kPool];
u16 sWait[kSlots];
u32 sClock = 0;
// 出現表が空の時：スライム、キノコ、スコーピオン、ゴーレム、ケサランパサラン、ゾンビクマ、ベビーナイト、フランケン
constexpr u32 kCommon[] = {0x2E4B10B2, 0x32EDEEE4, 0x97351DE0, 0x9C695ADD, 0x24D53DB8, 0x35E44638, 0x2517578F, 0x37A2F861};

inline u32 Random(u32 n) { return Call(0x001190A4, n); }        // 0 〜 n - 1

// 土台にするクエスト：話のクエスト（quCCNN00）は使わない。クリア済みの中で一番レベルが高いもの、無ければ一番低いもの
u32 PickQuest(u32 flags, u32 quests) {
    const u32 rows = At<u32>(quests + 0x10), count = At<u16>(quests + 0x1E);
    u32 best = 0;
    int bestScore = -100000;
    for (u32 i = 0; rows != 0 && i < count; i++) {
        const u32 row = rows + i * 0x70, number = At<u32>(row + 8) & 0x3FFFFF, index = (At<u32>(row + 0xC) & 0x0FFFFFFF) >> 20;
        if (At<u32>(row) == 0 || index == 0 || number % 100 == 0 || At<u32>(row + 0x24) == 0)
            continue;
        const int level = At<u32>(row + 0x10) & 0x3FF;
        const bool cleared = At<u8>(flags + 0x1290 + index / 8) >> (index % 8) & 1;
        const int score = cleared ? level : -1 - level;
        if (score > bestScore) {
            bestScore = score;
            best = row;
        }
    }
    return best;
}

// ゲームのスレッド。街の中で、ダンジョンの段階へ移る用意をする。args = 0x63FBBC の引数（+8 = 段階の共通の値）
bool Start(u32 args) {
    const u32 map = At<u32>(0x00804CB8), move = At<u32>(0x00804CB0), quest = Object(0x00804D30), quests = Object(0x00804FD8),
              flags = Object(0x00804CF0), battle = At<u32>(0x00804CA8), phase = At<u32>(args + 8);
    if (map == 0 || move == 0 || quest == 0 || quests == 0 || flags == 0 || battle == 0 || At<u32>(battle) != 0 || phase == 0)
        return false;
    if ((At<u32>(move) != 0 && At<u32>(move) != 3) || Call(0x00473290, map) != 0 || Call(0x003F39A8) != 0 ||
        (At<u32>(At<u32>(0x00804C7C) + 0x4E2C) >> 17 & 0xFF) != 0 || Call(0x003F04D0, 0x852EB369u) != 0)   // 最後 = 通信中
        return false;
    const u32 id = Call(0x004601D8, 0u);
    const u32 me = Call(0x006F5118, map, &id), here = Call(0x0065CEF4, map, map + 0x390BC), row = PickQuest(flags, quests);
    if (me == 0 || here == 0 || row == 0)
        return false;
    // クエストの開始（0x534568）と、戦闘付きの読み込み（0x64250C）が書く値のうち、行き先に関係ないもの
    Call(0x00122328, quest, At<u32>(row));
    Call(0x004623F8, row);
    Call(0x003F0620, 0xD477188Du, 1u, 1u);      // 1 階
    Call(0x001306A0, 0x207F66E1u, 3u, 1u);      // 戦闘付き
    Call(0x001306A0, 0x0BCB1ECBu, 3u, 1u);
    for (u32 i = 0; i < 3; i++)                 // 今立っている場所から始める
        At<u32>(here + 0x15C + i * 4) = At<u32>(me + 0x1C + i * 4);
    At<u8>(phase + 9) = 0xC;                    // 次の段階
    sClearTown = true;
    sLeaving = true;
    return true;
}

// 0x64026C の代わり。1 = 段階を終わって、上で書いた次の段階へ
u32 LeaveField() {
    const bool leaving = sLeaving;
    sLeaving = false;
    return leaving;
}

// 0x64096C の代わり。戦闘の場面を作る直前。街の人や物は、普段は読み込みの中で片付けている
u32 EnterDungeon(u32 app, u32 scene) {
    if (sClearTown) {
        sClearTown = false;
        // 街の動きの部品はキャラを番号で覚えている。戦闘はキャラの番号を配り直すので、残すと街の人の動きが自分や敵を動かす
        if (const u32 motions = At<u32>(0x00804CC0); motions != 0)
            Call(0x0054580C, motions, 1u);
        // 0 = 街の宝箱などの配置表も空にする（普段の出撃と同じ）。1 だと表が残り、街の場面の 0x47A038 が戦闘の直前に宝箱を作り直す。
        // その番号は戦闘で自分のキャラの物になるので、場所を離れると自分のキャラが消され、次の敵と同じキャラになる
        Call(0x00479D38, 0u);
        if (const u32 map = At<u32>(0x00804CB8); map != 0)
            Call(0x0066144C, map);              // 出口の扉（2 つ）も同じ処理がキャラ番号で消す
    }
    return Call(0x006BB5F0, app, scene);
}

struct Line { u32 shape, group; float a[3], b[3]; u32 zero; };
struct Hit { u8 pad[0x38]; u8 skip, pad2[3]; float at; };
static_assert(sizeof(Line) == 0x24 && sizeof(Hit) == 0x40);

u32 Cast(u32 map, const Line &line, Hit *hits, u32 max) {
    u32 count = 0;
    Call(0x006F77D8, map + 0x371A8, &line, hits, max, &count);
    return std::min(count, max);
}

// 自分から見える、同じくらいの高さの床を選ぶ
bool FindFloor(u32 map, const float *me, float *out) {
    static Hit hits[16];
    const float angle = Random(628) / 100.f, range = 150.f + Random(250);
    const float x = me[0] + std::sin(angle) * range, z = me[2] + std::cos(angle) * range;
    const Line wall = {2, 1, {me[0], me[1] + 40.f, me[2]}, {x, me[1] + 40.f, z}, 0};
    for (u32 i = 0, n = Cast(map, wall, hits, 16); i < n; i++)
        if (!hits[i].skip)
            return false;
    const Line down = {2, 1, {x, 10000.f, z}, {x, -10000.f, z}, 0};
    float best = 80.f;
    bool found = false;
    for (u32 i = 0, n = Cast(map, down, hits, 16); i < n; i++) {
        const float y = 10000.f - 20000.f * hits[i].at;
        if (hits[i].skip || std::fabs(y - me[1]) >= best)
            continue;
        best = std::fabs(y - me[1]);
        out[0] = x, out[1] = y, out[2] = z;
        found = true;
    }
    out[3] = angle + 3.1415927f;       // 自分の方を向く
    if (out[3] > 3.1415927f)
        out[3] -= 6.2831853f;
    return found;
}

// 戦闘中の自分の記録（+0x28 = キャラ、+0x30 = 移動の体）。終わりの片付けの間は 0
u32 Me() {
    const u32 p = At<u32>(0x00804CA8), mgr = p ? At<u32>(p) : 0;
    if ((sTown != T_STARTING && sTown != T_RUNNING) || mgr == 0 || At<u8>(mgr + 0x150) != 0 || (At<u8>(mgr + 0x28) & 0x40))
        return 0;
    return Call(0x004CA258, mgr);
}

// 自分と同じキャラか移動の体を使っている敵を探す
void FindShared(u32 mgr) {
    const u32 me = Me();
    for (u32 i = 0; me != 0 && sShared == 0 && i < 42; i++) {
        const u32 other = mgr + 0x18160 + i * 0xA70;
        if (other == me || At<u16>(other) == 0xFFFF)
            continue;
        if (At<u32>(me + 0x28) != 0 && At<u32>(other + 0x28) == At<u32>(me + 0x28))
            sShared = 0x101 + i;
        else if (At<u32>(me + 0x30) != 0 && At<u32>(other + 0x30) == At<u32>(me + 0x30))
            sShared = 1 + i;
    }
}

u32 NextMonster() {
    const u32 mine = sw_spawn_count, pool = sPoolCount;     // 「出現モンスター変更」の一覧があればそれ
    if (mine != 0)
        return sw_spawn_ids[Random(mine)];
    return pool != 0 ? sPool[Random(pool)] : 0;
}

// 出現の枠（管理 + 0x18、0x58 バイト × 0x48）に敵を 1 体足す。倒されるとゲームが枠を空ける（+9 の 0x02）
void AddMonster(u32 spawns, u32 mgr) {
    u32 empty = kSlots, alive = 0;
    for (u32 i = 0; i < kSlots; i++) {
        const u32 slot = spawns + 0x18 + i * 0x58;
        if (At<u32>(slot) == 0) {
            if (empty == kSlots)
                empty = i;
        } else if (At<u32>(slot) == kName + i) {
            if (At<u8>(slot + 8) == 3 && ++sWait[i] > 300) {   // 作れない敵だった
                At<u32>(slot) = At<u32>(slot + 0x30) = At<u32>(slot + 0x34) = 0;
                At<u8>(slot + 8) = At<u8>(slot + 9) = 0;
                continue;
            }
            alive++;
        }
    }
    if (++sClock < kEvery || alive >= kAlive || empty == kSlots)
        return;
    const u32 map = At<u32>(0x00804CB8), me = Call(0x004CA258, mgr);
    const u32 id = map != 0 && me != 0 ? NextMonster() : 0;
    float place[4];
    if (id == 0 || Call(0x003DCE6C, id) == 0 || !FindFloor(map, &At<float>(me + 0x34), place))
        return;                                         // 次のフレームでもう一度
    sClock = 0;
    sWait[empty] = 0;
    const u32 slot = spawns + 0x18 + empty * 0x58;
    // 前に使った敵の設定を残さない（ゲームの 0x61A9D0 と同じ値）。+0xA の 1 が残ると、指定した場所ではなく自分の位置に出る
    At<u8>(slot + 0xA) &= 0xC8;
    At<u32>(slot + 0xC) = At<u32>(slot + 0x14) = At<u32>(slot + 0x18) = At<u32>(slot + 0x1C) = 0;
    At<u16>(slot + 0x10) = 0;
    At<u32>(slot + 4) = 0;
    At<u8>(slot + 9) = 2;
    At<u32>(slot + 0x28) = 0;
    At<u32>(slot + 0x2C) = 0xFFFFFFFF;
    At<u32>(slot + 0x30) = id;
    At<u32>(slot + 0x34) = 0x40;                        // 普通の敵
    for (u32 i = 0; i < 4; i++)
        At<float>(slot + 0x38 + i * 4) = place[i];
    At<u8>(slot + 8) = 3;                               // 次の更新で出す
    At<u32>(slot) = kName + empty;
}

// 出る敵の種類を決める。このクエストの出現表から 4 種類まで、無ければよくいるモンスター
void MakePool() {
    std::vector<u32> all = CurrentSpawns();
    if (all.empty())
        all.assign(std::begin(kCommon), std::end(kCommon));
    u32 n = 0;
    while (n < kPool && !all.empty()) {
        const u32 k = Utils::Random(0, all.size() - 1);
        sPool[n++] = all[k];
        all.erase(all.begin() + k);
    }
    sPoolCount = n;
}

void Finish(const char *text) {
    RestoreAll();
    sTown = T_OFF;
    if (sEntry != nullptr && sEntry->IsActivated())
        sEntry->Disable();
    OSD::Notify(text);
}
} // namespace

// ゲームのスレッド。街を自由に動ける間、毎フレーム（Mission.cpp の FieldButton から）。true = このフレームの操作は終わり
bool TownFieldStep(u32 args) {
    if (sResetQuest) {
        sResetQuest = false;
        if (const u32 quest = Object(0x00804D30))
            Call(0x00122328, quest, 0u);
    }
    if (sTown != T_ASKED)
        return false;
    sTown = T_STARTING;
    if (Start(args))
        return true;
    sRefused = true;
    return false;
}

// ゲームのスレッド。TownSpawn.s から。1 = 消さない
extern "C" u32 __attribute__((used)) TownKeepChara(const u32 *chara, u32 from) {
    const u32 me = *chara != 0 ? Me() : 0;
    if (me == 0 || At<u32>(me + 0x28) != *chara)
        return 0;
    sKept = from;
    return 1;
}
extern "C" u32 __attribute__((used)) TownKeepBody(u32 body, u32 from) {
    const u32 me = body != 0 && from != 0x0049CDEC && from != 0x0049C9E0 ? Me() : 0;     // 戦闘が自分の記録ごと片付ける 2 か所は通す
    if (me == 0 || At<u32>(me + 0x30) != body)
        return 0;
    sKept = from;
    return 1;
}

// ゲームのスレッド。戦闘の間、毎フレーム（TownSpawn.s から）
extern "C" void __attribute__((used)) TownBattleStep(u32 spawns) {
    const u32 mgr = spawns - 0x8CB90;
    if (At<u8>(mgr + 0x150) != 0 || (At<u8>(mgr + 0x28) & 0x40))      // もう終わっている
        return;
    if (sTown == T_ENDING)
        Call(0x004D49E8, mgr);                                          // ゲームの「あきらめる」と同じ
    else if (sTown == T_RUNNING && At<u8>(spawns + 0x2258) != 0)
        AddMonster(spawns, mgr);
    FindShared(mgr);
}

void TownDungeon(MenuEntry *entry) {
    if (!IsSupportedBuild())
        return;
    if (!entry->IsActivated()) {
        if (sTown == T_ASKED)
            Finish("Town dungeon: OFF");
        else if (sTown == T_STARTING || sTown == T_RUNNING)
            sTown = T_ENDING;
        return;
    }
    if (!entry->WasJustActivated())
        return;
    sEntry = entry;
    const char *error = nullptr;
    if (sTown != T_OFF)
        error = "Town dungeon: still ending, wait";
    else if (GetBattleManager() != 0)
        error = "Town dungeon: use it in town";
    else if (!InstallFieldHook() || !ApplyAll()) {
        RestoreAll();
        error = "Town dungeon: the game code is different";
    }
    if (error != nullptr) {
        entry->Disable();
        OSD::Notify(error);
        return;
    }
    sFrames = sGone = sClock = 0;
    sPoolCount = sKept = sShared = 0;
    sRefused = false;
    sLeaving = false;
    sClearTown = false;
    sTown = T_ASKED;
}

// プラグインのスレッド。毎フレーム（メニューのコールバック）
void TownDungeonTick(void) {
    if (sTown == T_OFF)
        return;
    if (sRefused) {
        sRefused = false;
        Finish("Town dungeon: cannot start here");
        return;
    }
    const bool battle = GetBattleManager() != 0;
    sFrames++;
    if (sTown == T_ASKED) {
        if (sFrames > 120)              // 街を動ける状態にならない（タイトル、イベント中など）
            Finish("Town dungeon: use it in town");
    } else if (battle) {
        sGone = 0;
        sFrames = 0x10000;              // 一度は始まった
        if (sTown == T_STARTING) {
            sTown = T_RUNNING;
            OSD::Notify("Town dungeon: ON");
        }
        static u32 shownKept, shownShared;
        if (const u32 kept = sKept; kept != shownKept && (shownKept = kept) != 0)
            OSD::Notify(Utils::Format("Town dungeon: protected %06X", kept));
        if (const u32 shared = sShared; shared != shownShared && (shownShared = shared) != 0)
            OSD::Notify(Utils::Format("Town dungeon: overlap %03X", shared));
        u8 ready = 0;
        if (sPoolCount == 0 && Process::Read8(GetBattleManager() + 0x8CB90 + 0x2258, ready) && ready != 0)
            MakePool();
    } else if (sFrames >= 0x10000) {
        if (++sGone > 30)               // リタイアか OFF で街に戻った
            Finish("Town dungeon: OFF");
    } else if (sFrames > 3600) {        // 1 分待っても戦闘にならない
        sResetQuest = true;
        Finish("Town dungeon: could not start");
    }
}
} // namespace SW
