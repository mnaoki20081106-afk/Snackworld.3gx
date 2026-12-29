// C++20 / Items.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — アイテムフォルダ
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include "MenuStyle.hpp"
#include "Editor.hpp"
#include "JaraEditor.hpp"
#include "SnackEditor.hpp"
#include "FashionData.hpp"
#include "FashionEditor.hpp"
#include "GetList.hpp"
#include "EditorCommon.hpp"
#include "JaraData.hpp"
#include "JaraTables.hpp"
#include "SnackData.hpp"
#include "SwGame.hpp"
#include <algorithm>
#include <string>
#include <vector>

namespace SW {
using namespace CTRPluginFramework;

namespace {

// ---- 値と場所（Update 版 code.bin / AR コード由来） ----
namespace item {
    constexpr u32 MoneyMax     = 99999999;        // 0x44A7FC の上限リテラル 0x5F5E0FF
    constexpr u32 CountMax     = 999;
    constexpr u32 CpMax        = 999999;          // 0x3F5938 / 0x3F5970 の上限リテラル 0xF423F
    constexpr u32 CpGlobal     = 0x00804CF8;      // [[G]+0x10]+0x84 = CP（0x4851D4: ldr r0,=0x804CF8; ldr r0,[r0]; ldr r0,[r0,#0x10]; bl 0x3F5938）
    constexpr u32 CpOffset     = 0x84;
    // 増減の命令（ここを差し替えて「減らない / 使用後 ○○」にする）
    constexpr u32 MoneySite    = 0x0044A80C;      // adds r1,r1,r2   (r1 = 増減, r2 = 今の額)   関数は push {r4,lr} なので BL 可
    constexpr u32 MoneyOrig    = 0xE0911002;
    constexpr u32 ItemSite     = 0x005151E4;      // sub r1,r1,r7    (r1 = 今の個数, r7 = 使う数)  関数は pop {..,pc} なので BL 可
    constexpr u32 ItemOrig     = 0xE0411007;
    // 0x5151D8: cmp r1,r7 / strhls r8,[r0,#8] / bls 0x515204 … 個数 <= 使う数 のときは 0 にして枠ごと消す（0x51DFDC）。
    // ここを通ると site まで来ないので、最後の 1 個などは減る。2 命令を nop にして必ず site を通す
    constexpr u32 ItemPre      = 0x005151DC;
    constexpr u32 CpSite       = 0x003F5944;      // adds r2,r2,r1   (r2 = 今の CP, r1 = 増減)    葉関数（bx lr）なので B で行って B で戻る
    constexpr u32 CpOrig       = 0xE0922001;
    constexpr u32 CpResume     = 0x003F5948;
}


u32 ReadCpObj() {
    u32 g = 0, obj = 0;
    if (!Process::Read32(item::CpGlobal, g) || g < 0x08000000 || g >= 0x40000000) return 0;
    if (!Process::Read32(g + 0x10, obj) || obj < 0x08000000 || obj >= 0x40000000) return 0;
    return obj;
}

void WriteMoney(u32 v)     { Process::Write32(Addr::Money, v); }
// ---- アイテム / 素材の個数 ----
// 所持品 = [[0x804CE0]+0x10]。分類 n の記述子 = 所持品 + 4 + n*0x2C（0 = 消費、1 = 素材、6 = だいじなもの）:
//   +4 プールの先頭、+0xC 所持数、+0x14 u16 枠の数、+0x16 u16 1 件の大きさ、+0x18 使用中ビット表、+0x1C ビット数
// アイテム・素材の 1 件は 0x10 バイト（作成 0x7542A0）: +0 vtable、+4 ハンドル、+8 マスターID、+0xC u16 の個数。
// 枠はアイテム 128 / 素材 256。入れ物が読めないときは、元の AR コード由来の固定ループ（アイテム 0x4D 件 / 素材 0xDF 件）。
constexpr u32 InvGlobal = 0x00804CE0;
constexpr u32 DbGlobal  = 0x00804D98;   // [[G]+0x10] = マスター
constexpr u32 FlagGlobal = 0x00804CF0;  // [[G]+0x10] = 記録（無いときに 0x3F15D8 を呼ぶとゲームが止まる）

bool HeapPtr(u32 p) { return p >= 0x08000000 && p < 0x40000000; }

// [[g]+0x10]。読めなければ 0
u32 ReadObj(u32 g) {
    u32 a = 0, b = 0;
    if (!Process::Read32(g, a) || !HeapPtr(a) || !Process::Read32(a + 0x10, b) || !HeapPtr(b)) return 0;
    return b;
}

struct InvCat { u32 pool, cap, bits; };

// kind 0 = アイテム、1 = 素材
bool FindCat(int kind, InvCat &out) {
    const u32 inv = ReadObj(InvGlobal);
    if (inv == 0) return false;
    const u32 d = inv + 4 + kind * 0x2C;
    u32 nbits = 0;
    u16 cap = 0, stride = 0;
    if (!Process::Read32(d + 4, out.pool) || !HeapPtr(out.pool)) return false;
    if (!Process::Read16(d + 0x14, cap) || !Process::Read16(d + 0x16, stride) || stride != 0x10 || cap == 0) return false;
    if (!Process::Read32(d + 0x18, out.bits) || !HeapPtr(out.bits) || !Process::Read32(d + 0x1C, nbits) || nbits < cap) return false;
    out.cap = cap;
    return true;
}

// 使用中の枠の個数（+0xC の u16）を v にする。見つからなければ false
bool WriteCounts(int kind, u32 v) {
    InvCat c;
    if (!FindCat(kind, c)) return false;
    for (u32 i = 0; i < c.cap; ++i) {
        u32 w = 0;
        if (!Process::Read32(c.bits + (i >> 5) * 4, w) || !((w >> (i & 31)) & 1)) continue;
        Process::Write16(c.pool + i * 0x10 + 0xC, static_cast<u16>(v));
    }
    return true;
}

void WriteItems(u32 v) {
    if (WriteCounts(0, v)) return;
    for (u32 i = 0; i < 0x4D; i++) Process::Write32(Addr::Items + i * 0x10, v);
}
void WriteMaterials(u32 v) {
    if (WriteCounts(1, v)) return;
    for (u32 i = 0; i < 0xDF; i++) Process::Write16(Addr::Materials + i * 0x10, static_cast<u16>(v));
}
void WriteCp(u32 v)        { if (u32 o = ReadCpObj()) Process::Write32(o + item::CpOffset, v); }

bool AskNumber(const std::string &title, u32 maxV, u32 &v) {
    Keyboard kb(title + "（0〜" + std::to_string(maxV) + "）");
    kb.IsHexadecimal(false);
    u32 x = v;
    if (kb.Open(x, v) < 0) return false;
    v = x > maxV ? maxV : x;
    return true;
}

// ---- ⚙️ 値を書き続けるエントリ ----
struct ValueArg {
    void (*write)(u32);
    u32 value, maxV;
    std::string title, unit;
};

void ValueFunc(MenuEntry *e) {
    if (!IsSupportedBuild() || !e->IsActivated()) return;
    auto *a = reinterpret_cast<ValueArg *>(e->GetArg());
    a->write(a->value);
}

void ValueMenu(MenuEntry *e) {
    auto *a = reinterpret_cast<ValueArg *>(e->GetArg());
    if (!AskNumber(a->title, a->maxV, a->value)) return;
    SetEntrySuffix(e, Cyan(std::to_string(a->value) + a->unit));
    SetGearConfigured(e);
}

MenuEntry *MakeValueEntry(const std::string &name, void (*write)(u32), u32 def, u32 maxV, const std::string &unit,
                          const std::string &note) {
    MenuEntry *e = AsGearCheck(new MenuEntry(name, ValueFunc, ValueMenu, note));
    e->SetArg(new ValueArg{write, def, maxV, name, unit});
    SetEntrySuffix(e, Cyan(std::to_string(def) + unit));
    return e;
}

// ---- 入手（ゲームの関数で、持っていない物の枠を作る） ----
using FindFn = u32 (*)(u32 cat, u32 id);                                  // → ハンドル。無ければ 0
using AddFn  = u32 (*)(u32 cat, u32 id, u32 count);                       // アイテム・素材
using AddCatFn = u32 (*)(u32 cat, u32 n, u32 id, u32 count, u32 arg);     // 分類ごとの入手
using FlagFn = void (*)(u32 index, u32 arg, u32 on);                      // 入手済みの記録
const FindFn   GameFind   = reinterpret_cast<FindFn>(0x0058767C);
const AddFn    GameAdd    = reinterpret_cast<AddFn>(0x007542A0);
const AddCatFn GameAddCat = reinterpret_cast<AddCatFn>(0x0058774C);
const FlagFn   GameFlag   = reinterpret_cast<FlagFn>(0x003F15D8);

// 説明文が無い没のだいじなもの（実機で確認した 14 件）
constexpr u32 kUnusedKeyItems[] = {
    0x0A148E87, // ドラゴンハート
    0x2139DD44, // 伝説のガトリング
    0x3822EC05, // ぶっといメス
    0x77637AC2, // ぶっとい触手♡
    0x6E784B83, // ゴルゴーンの金の玉
    0x45551840, // 古代のムフフ本♡
    0x5C4E2901, // 超絶リッチな腕時計
    0xDBD635CE, // スーパーポテト
    0xC2CD048F, // 秘密の日記帳
    0x12CDD5F1, // アブナイリンゴ
    0x0BD6E4B0, // フェニックスの飾り羽
    0x20FBB773, // とろっとろステーキ
    0x39E08632, // 若き日の企画書
    0x5D8C4336, // 伝説のキノコ
};

// 所持品とマスター。セーブを読み込む前（何も持っていない）なら false
bool ReadBag(u32 &inv, u32 &db) {
    inv = ReadObj(InvGlobal);
    db  = ReadObj(DbGlobal);
    if (inv == 0 || db == 0 || ReadObj(FlagGlobal) == 0) return false;
    u32 owned = 0;
    for (u32 n : {0u, 1u, 6u}) {
        u32 c = 0;
        Process::Read32(inv + 4 + n * 0x2C + 0xC, c);
        owned += c;
    }
    return owned != 0;
}

// 入手済みの記録を付ける（だいじなものだけ）
void MarkObtained(u32 rec) {
    u16 flag = 0;
    if (Process::Read16(rec + 0xE, flag) && flag != 0) GameFlag(flag, 3, 1);
}

// 条件は付けない（除くのは add の中のブラックリストだけ）。key = true（だいじなもの）は、作ったら記録を付ける
// マスターの表（table: +0 先頭、+0xE s16 件数）を回して、持っていない物を add で作る。作った件数を返す
template <class Add>
u32 AddMissing(u32 cat, u32 table, u32 stride, bool key, Add add) {
    u32 rec = 0, made = 0;
    u16 n = 0;
    if (!Process::Read32(table, rec) || !HeapPtr(rec) || !Process::Read16(table + 0xE, n)) return 0;
    for (u32 i = 0; i < n && i < 0x400; ++i, rec += stride) {
        u32 id = 0;
        if (!Process::Read32(rec, id) || id == 0) continue;
        if (GameFind(cat, id) == 0) {
            if (!add(id)) continue;
            ++made;
        }
        if (key) MarkObtained(rec);
    }
    return made;
}

// 全アイテム・全素材を count 個にする。made = 新しく作った種類（アイテム、素材）
void MakeAllItems(u32 inv, u32 db, u32 count, u32 (&made)[2]) {
    for (u32 k = 0; k < 2; ++k) {   // 0 = 消費（db+0x98）、1 = 素材（db+0xB4）
        const u32 cat = inv + 4 + k * 0x2C;
        made[k] = AddMissing(cat, db + 0x98 + k * 0x1C, 0x28, false, [&](u32 id) { return GameAdd(cat, id, 1) != 0; });
        WriteCounts(k, count);
    }
}

u32 MakeAllKeyItems(u32 inv, u32 db) {
    const u32 cat = inv + 4 + 6 * 0x2C;
    return AddMissing(cat, db + 0xD0, 0x24, true, [&](u32 id) {
        for (u32 b : kUnusedKeyItems)
            if (b == id) return false;
        return GameAddCat(cat, 6, id, 1, 0) != 0;
    });
}

void GetAllItems(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    static u32 sCount = item::CountMax;
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) { MessageBox("セーブを読み込んでから使ってください")(); return; }
    if (!AskNumber("全アイテム・全素材をいくつにするか", item::CountMax, sCount)) return;
    if (sCount == 0) sCount = 1;
    u32 made[2];
    MakeAllItems(inv, db, sCount, made);
    SetEntrySuffix(e, std::to_string(sCount) + "個");
    MessageBox(Utils::Format("新しく入手: アイテム %u 種類・素材 %u 種類\n全部 %u にしました",
                             (unsigned)made[0], (unsigned)made[1], (unsigned)sCount))();
}

void GetAllKeyItems(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) { MessageBox("セーブを読み込んでから使ってください")(); return; }
    const u32 made = MakeAllKeyItems(inv, db);
    MessageBox(Utils::Format("新しく入手: だいじなもの %u 種類", (unsigned)made))();
}

// ---- ジャラ / スナックを選んで入手（ゲームが報酬を渡すときと同じ関数。0x56E218 のプレゼントの受け取り） ----
using CanGetFn = u32 (*)(u32 id, u32 count);                              // 空きがあれば 0 以外
using GetItemFn = u32 (*)(u32 id, u32 count);                             // → ハンドル。ワザ・ブレイク・おまけ・色もゲームが決める
const CanGetFn  GameCanGet  = reinterpret_cast<CanGetFn>(0x00679FF8);
const GetItemFn GameGetItem = reinterpret_cast<GetItemFn>(0x0067C53C);

constexpr u32 SnackGlobal = 0x00804CD0;   // [[G]+0x10] = スナックの入れ物
constexpr u32 PartyGlobal = 0x00804CD8;   // [[G]+0x10] = 編成（+0xEC: 組 0 = おとも 4 枠、組 1 = 一覧 319 枠）
constexpr u32 CharaGlobal = 0x00804D78;   // [[G]+0x10] = キャラのマスター
constexpr u32 SnackCat    = 6;
struct SnackOpt {                         // 0x3DEDE8 の第 3 引数（中身は 0x56E218 と同じ。組だけ 1 = 一覧に固定）
    u8 group = 1, z1 = 0, z2 = 0, z3 = 0, from = 0, pad[3] = {};
    u32 source = 0;
    u8 variant = 0, kizuna = 0xFF, end[2] = {};
};
static_assert(sizeof(SnackOpt) == 0x10);
using CharaRecFn  = u32 (*)(u32 id);
using GroupFullFn = u32 (*)(u32 groups, u32 group, u32 add, u32 a, u32 b); // 0 = 空きあり
using CanBeFn     = u32 (*)(u32 id, u32 cat);                              // 仲間にできる印
using GetSnackFn  = u32 (*)(u32 cat, u32 id, SnackOpt *opt);               // → ハンドル
const CharaRecFn  GameCharaRec  = reinterpret_cast<CharaRecFn>(0x003DCE6C);
const GroupFullFn GameGroupFull = reinterpret_cast<GroupFullFn>(0x006E6094);
const CanBeFn     GameCanBe     = reinterpret_cast<CanBeFn>(0x003DD1E0);
const GetSnackFn  GameGetSnack  = reinterpret_cast<GetSnackFn>(0x003DEDE8);

// ボス: 0x3DEDE8 の中の判定 0x3DEEFC bl 0x3DD1E0 が 0 を返して断られる（ボス技・ボススナック保存の 0x449D58 と同じ判定）。
// 呼ぶ間だけ mov r0,#1 にして、普通のスナックと同じ処理で渡す。ロード時に外されないよう、保存も ON にする
u32 GetBossSnack(u32 id, SnackOpt *opt) {
    static CodePatch gate(0x003DEEFC, {0xE3A00001});
    if (!EnsureBossKeep() || !gate.Apply()) return 0;
    const u32 h = GameGetSnack(SnackCat, id, opt);
    gate.Restore();
    return h;
}

// ゲームのメモリ管理が使用中のところで止まっていたら、呼ぶと固まる。[[0x80474C]+0x58] > 0 が空いている印
bool HeapFree() {
    u32 heap = 0, lock = 0;
    return Process::Read32(0x0080474C, heap) && heap != 0 && Process::Read32(heap + 0x58, lock) && static_cast<s32>(lock) > 0;
}

} // namespace

// ストーリースキップ用。ゲームのスレッドで呼ぶ（libc は使わない）。渡せない時だけ false
static u32 StoryObj(u32 slot) {
    const u32 p = *reinterpret_cast<u32 *>(slot);
    return p != 0 ? *reinterpret_cast<u32 *>(p + 0x10) : 0;
}

bool StoryGiveItem(u32 id) {
    const u32 db = StoryObj(0x00804D98);
    const u32 rec = db ? reinterpret_cast<u32 (*)(u32, u32, u32)>(0x006D96D0)(db, id, 0) : 0;
    if (rec == 0) return false;
    if (*reinterpret_cast<u8 *>(rec + 0xC) == 100) {   // ライセンス: 記録を立てるだけ（もうあれば何もしない）
        GameGetItem(id, 1);
        return true;
    }
    if (reinterpret_cast<u32 (*)(u32)>(0x003F13B8)(*reinterpret_cast<u16 *>(rec + 0xE)) != 0) return true;   // 前に入手した
    return GameCanGet(id, 1) != 0 && GameGetItem(id, 1) != 0;
}

bool StoryGiveSnack(u32 id, u32 variant) {
    const u32 box = StoryObj(SnackGlobal), party = StoryObj(PartyGlobal);
    if (box == 0 || party == 0) return false;
    const u32 pool = box + 0x10C, base = *reinterpret_cast<u32 *>(pool + 4), used = *reinterpret_cast<u32 *>(pool + 0x18);
    const u32 cap = *reinterpret_cast<u16 *>(pool + 0x14);
    for (u32 i = 0; base != 0 && used != 0 && i < cap; i++)
        if ((*reinterpret_cast<u32 *>(used + i / 32 * 4) >> (i % 32) & 1) && *reinterpret_cast<u32 *>(base + i * 0x60 + 8) == id)
            return true;
    SnackOpt opt;
    opt.variant = variant;
    if (GameCharaRec(id) == 0 || GameGroupFull(party + 0xEC, opt.group, 0, 0, 0) != 0) return false;
    return GameGetSnack(SnackCat, id, &opt) != 0;
}

namespace {
// 1 件渡す。出す文を返す
std::string GiveJara(u32 id, const std::string &name) {
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) return "セーブを読み込んでから使ってください";
    if (!HeapFree()) return "ゲームが処理中でした。もう一度実行してください";
    if (GameCanGet(id, 1) == 0) return name + "\nは入手できません（持ち物がいっぱいか、ゲームのデータに無い）";
    if (GameGetItem(id, 1) == 0) return name + "\nを入手できませんでした";
    return name + "\nを入手しました";
}

std::string GiveSnack(u32 id, const std::string &name) {
    u32 inv = 0, db = 0;
    const u32 box = ReadObj(SnackGlobal), party = ReadObj(PartyGlobal);
    if (!ReadBag(inv, db) || box == 0 || party == 0 || ReadObj(CharaGlobal) == 0) return "セーブを読み込んでから使ってください";
    if (!HeapFree()) return "ゲームが処理中でした。もう一度実行してください";
    if (GameCharaRec(id) == 0) return name + "\nは、ゲームのデータに無いので入手できません";
    SnackOpt opt;
    if (GameGroupFull(party + 0xEC, opt.group, 0, 0, 0) != 0) return "スナックがいっぱいで入手できません";
    const u32 h = GameCanBe(id, SnackCat) != 0 ? GameGetSnack(SnackCat, id, &opt) : GetBossSnack(id, &opt);
    if (h == 0) return name + "\nを入手できませんでした";
    return name + "\nを入手しました";
}

// 一覧から選ぶ → 入手、を B で閉じるまで繰り返す
void GetJara(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    static u32 last = 0;
    std::string name;
    for (;;) {
        const bool ok = sw::PickJaraForReward(last, last, name, true);
        sw::RestoreEditorMenuScreens();
        if (!ok) return;
        MessageBox(GiveJara(last, name))();
    }
}

void GetSnack(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    static u32 last = 0;
    std::string name;
    for (;;) {
        const bool ok = sw::PickSnackForGet(last, last, name);
        sw::RestoreEditorMenuScreens();
        if (!ok) return;
        MessageBox(GiveSnack(last, name))();
    }
}

// ---- 持っていないジャラ / スナックを 1 つずつ入手（歯車: 実行 / 設定） ----
constexpr const char *kTableDir = "/luma/plugins/00040000001C1800/jara/";
using LimitFn = u32 (*)(u32 inv, u32 cat);           // 分類の上限（ジャラは 200 / 280 / 360。拡張のフラグで変わる）
const LimitFn GameLimit = reinterpret_cast<LimitFn>(0x006E5268);

u32 sGetLevel = 10;      // ジャラレベル 1〜10
u32 sGetHearts = 14;     // きずな。ハート半分 = 1

std::string HalfText(u32 h) { return std::to_string(h / 2) + (h & 1 ? ".5" : ""); }
void AllJaraName(MenuEntry *e)  { e->Name() = "全ジャラ入手（ジャラレベル：" + Cyan(std::to_string(sGetLevel)) + "）"; }
void AllSnackName(MenuEntry *e) { e->Name() = "全スナック入手（♡：" + Cyan(HalfText(sGetHearts)) + "）"; }

bool Has(const std::vector<u32> &v, u32 id) { return std::find(v.begin(), v.end(), id) != v.end(); }

// 持っていない武器のジャラ。変身ジャラは、変身した後の ID を渡しても元の方になる（0x5203D4）ので、元の方だけで数える
bool ListMissingJara(const sw::JaraAccess &acc, std::vector<sw::GetItem> &out) {
    sw::Table t;
    std::vector<sw::MasterRec> master;
    std::vector<sw::JaraSlot> owned;
    if (!t.Load(std::string(kTableDir) + "jara.csv") || !acc.ListMaster(master) || !acc.ListOwned(owned)) return false;
    std::vector<u32> have, base;
    for (const sw::JaraSlot &s : owned) have.push_back(s.rec.MasterId());
    for (const sw::MasterRec &m : master) {
        u32 pair = 0, b = 0;
        const bool changed = m.type == sw::db::Weapon.type && Process::Read32(m.addr + sw::db::RecTransform, pair) && HeapPtr(pair)
                             && Process::Read32(pair, b) && b != m.id;
        base.push_back(changed ? b : m.id);
        if (changed && Has(have, m.id)) have.push_back(b);   // 変身した方を持っていれば、元の方もある
    }
    for (size_t i = 0; i < master.size(); ++i) {
        const sw::TableEntry *e = t.Find(master[i].id);
        if (master[i].type != sw::db::Weapon.type || e == nullptr || base[i] != master[i].id || Has(have, master[i].id)) continue;
        out.push_back({master[i].id, sw::ExtraInt(e, sw::col::JRarIdx), sw::JaraDisplayName(e)});
    }
    sw::SortByRare(out);
    return true;
}

// 持っていない図鑑のスナック。bosses = その中のボスの id
bool ListMissingSnack(const sw::SnackAccess &acc, std::vector<sw::GetItem> &out, std::vector<u32> &bosses) {
    sw::Table t;
    std::vector<sw::SnackSlot> owned;
    if (!t.Load(std::string(kTableDir) + "snack.csv") || !acc.ListOwned(owned)) return false;
    std::vector<u32> have;
    for (const sw::SnackSlot &s : owned) have.push_back(s.rec.ParamId());
    for (const sw::TableEntry &x : t.All())
        if (x.category != "図鑑外" && !Has(have, x.id) && GameCharaRec(x.id) != 0) {
            out.push_back({x.id, sw::ExtraInt(&x, sw::col::SRare), x.name});
            if (x.category == "ボス") bosses.push_back(x.id);
        }
    sw::SortByRare(out);
    return true;
}

// 一覧を出して確認する。入手する物が無ければ知らせて false
bool AskGet(const std::string &title, const std::string &what, const std::vector<sw::GetItem> &items,
            const std::vector<sw::GetRoom> &rooms, const char *pack, int size) {
    if (items.empty()) { MessageBox(what + "は全部持っています")(); return false; }
    const bool ok = sw::ConfirmGet(title, what, items, rooms, pack, size);
    sw::RestoreEditorMenuScreens();
    return ok;
}

void ReportAll(const std::string &what, u32 made, u32 total, u32 failed) {
    std::string t = what + Utils::Format("を %u / %u 種類入手しました", (unsigned)made, (unsigned)total);
    if (failed) t += Utils::Format("\n（設定できなかった物: %u）", (unsigned)failed);
    MessageBox(t + "\n\n日記を書いて、セーブしてください")();
}

// 1 つずつ渡してジャラレベルを level にする。made = 渡した数、failed = レベルを書けなかった数
void MakeJara(sw::JaraAccess &acc, const std::vector<sw::GetItem> &ids, u32 level, u32 &made, u32 &failed) {
    for (const sw::GetItem &g : ids) {
        const u32 id = g.id;
        if (!HeapFree()) break;
        if (GameCanGet(id, 1) == 0) continue;
        const u32 h = GameGetItem(id, 1);
        if (h == 0) continue;
        ++made;
        sw::JaraSlot s;
        if (!acc.Read(h & 0xFFF, s)) { ++failed; continue; }
        const sw::JaraRecord base = s.rec;
        s.rec.SetLevel(level);
        if (s.rec.Limit() < sw::LimitNeededFor(level)) s.rec.SetLimit(sw::LimitNeededFor(level));
        if (!acc.Write(s, base)) ++failed;
    }
}

void RunAllJara() {
    u32 inv = 0, db = 0;
    sw::JaraAccess acc;
    std::vector<sw::GetItem> ids;
    if (!ReadBag(inv, db) || !acc.Refresh()) { MessageBox("セーブを読み込んでから使ってください")(); return; }
    if (!ListMissingJara(acc, ids)) { MessageBox("ジャラを読めません\n「3gxを更新」で入れ直してください")(); return; }
    u32 owned = 0;
    Process::Read32(inv + 4 + sw::inv::CatJara * 0x2C + 0xC, owned);
    const u32 limit = GameLimit(inv, sw::inv::CatJara);
    if (!AskGet("全ジャラ入手", "ジャラ", ids, {{"", (u32)ids.size(), limit > owned ? limit - owned : 0}}, "jara_icons.bin", 44)) return;
    u32 made = 0, failed = 0;
    MakeJara(acc, ids, sGetLevel, made, failed);
    if (made == 0) { MessageBox("入手できませんでした。\nもう一度実行してください")(); return; }
    ReportAll("ジャラ", made, ids.size(), failed);
}

// 1 体ずつ渡してきずなを hearts（ハート半分 = 1）にする。story = 話でもらう仲間は、その時と同じ色にする
void MakeSnack(sw::SnackAccess &acc, u32 party, const std::vector<sw::GetItem> &ids, u32 hearts, u32 &made, u32 &failed, bool story = false) {
    const u32 points = hearts * sw::snack::PointsPerHalfHeart;
    u32 stage = 0;
    while (stage < 2 && sw::KizunaCapFor(stage) < points) ++stage;     // このきずなに要る限界突破
    for (const sw::GetItem &g : ids) {
        const u32 id = g.id;
        if (!HeapFree()) break;
        SnackOpt opt;
        if (story) opt.variant = std::max(0, StoryVariant(id));
        if (GameGroupFull(party + 0xEC, opt.group, 0, 0, 0) != 0) break;
        const u32 h = GameCanBe(id, SnackCat) != 0 ? GameGetSnack(SnackCat, id, &opt) : GetBossSnack(id, &opt);
        if (h == 0) continue;
        ++made;
        sw::SnackSlot s;
        if (!acc.Read(h & 0xFFF, s)) { ++failed; continue; }
        if (s.rec.Limit() < stage) s.rec.SetLimit(stage);
        s.rec.SetKizuna(points);
        if (!acc.Write(s)) ++failed;
    }
}

void RunAllSnack() {
    u32 inv = 0, db = 0;
    const u32 box = ReadObj(SnackGlobal), party = ReadObj(PartyGlobal);
    sw::SnackAccess acc;
    std::vector<sw::GetItem> ids;
    if (!ReadBag(inv, db) || box == 0 || party == 0 || ReadObj(CharaGlobal) == 0 || !acc.Refresh()) {
        MessageBox("セーブを読み込んでから使ってください")();
        return;
    }
    std::vector<u32> bosses;
    if (!ListMissingSnack(acc, ids, bosses)) { MessageBox("スナックを読めません\n「3gxを更新」で入れ直してください")(); return; }
    if (!bosses.empty()) {   // 持っていないボスがいる時だけ聞く
        const std::string n = std::to_string(bosses.size()) + "体";
        const int r = Keyboard("全スナック入手\n持っていないボスが" + n + "います。", {"ボスも入手する", "ボスは入手しない"}).Open();
        if (r < 0) return;
        if (r == 1) {
            ids.erase(std::remove_if(ids.begin(), ids.end(), [&](const sw::GetItem &g) { return Has(bosses, g.id); }), ids.end());
            if (ids.empty()) { MessageBox("ボス以外のスナックは全部持っています")(); return; }
        }
    }
    u32 room = 0;
    while (room < 400 && GameGroupFull(party + 0xEC, 1, room, 0, 0) == 0) ++room;   // 一覧は 319 枠
    if (!AskGet("全スナック入手", "スナック", ids, {{"", (u32)ids.size(), room}}, "snack_faces.bin", 32)) return;
    u32 made = 0, failed = 0;
    MakeSnack(acc, party, ids, sGetHearts, made, failed);
    if (made == 0) { MessageBox("入手できませんでした。\nもう一度実行してください")(); return; }
    ReportAll("スナック", made, ids.size(), failed);
}

void GetAllJara(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    for (;;) {
        const int r = Keyboard("全ジャラ入手", {"実行する", "ジャラレベルを変える（今 " + std::to_string(sGetLevel) + "）"}).Open();
        if (r == 0) RunAllJara();
        if (r != 1) return;
        Keyboard kb("ジャラレベル（1〜10）");
        kb.IsHexadecimal(false);
        u32 v = sGetLevel;
        if (kb.Open(v, v) < 0) continue;
        sGetLevel = v < 1 ? 1 : v > 10 ? 10 : v;
        AllJaraName(e);
    }
}

void GetAllSnack(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    for (;;) {
        const int r = Keyboard("全スナック入手", {"実行する", "きずなを変える（今 ♡" + HalfText(sGetHearts) + "）"}).Open();
        if (r == 0) RunAllSnack();
        if (r != 1) return;
        float v = sGetHearts / 2.0f;
        if (Keyboard("きずな（0〜7、0.5刻み）").Open(v, v) < 0) continue;
        sGetHearts = !(v > 0.0f) ? 0 : v >= 7.0f ? 14 : static_cast<u32>(v * 2.0f + 0.5f);
        AllSnackName(e);
    }
}

// ---- 防具（あたま / からだ / アクセサリー） ----
u32 sFashionLevel = 5;   // ぼうぐレベル 1〜5

void AllFashionName(MenuEntry *e) { e->Name() = "全装備入手（" + Cyan(std::to_string(sFashionLevel)) + "）"; }

void GetFashion(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    static u32 last = 0;
    std::string name;
    for (;;) {
        const bool ok = sw::PickFashionForGet(last, last, name);
        sw::RestoreEditorMenuScreens();
        if (!ok) return;
        MessageBox(GiveJara(last, name))();   // 渡し方はジャラと同じ（0x679FF8 / 0x67C53C）
    }
}

// 持っていない防具。空きは部位ごとに別
bool ListMissingFashion(const sw::FashionAccess &acc, u32 inv, std::vector<sw::GetItem> &ids, std::vector<sw::GetRoom> &rooms) {
    namespace fa = sw::fashion;
    static const char *const kParts[] = {"あたま", "からだ", "アクセサリー"};
    sw::Table t;
    std::vector<sw::MasterRec> master;
    std::vector<sw::FashionSlot> owned;
    if (!t.Load(std::string(kTableDir) + "fashion.csv") || !acc.ListMaster(master) || !acc.ListOwned(owned)) return false;
    std::vector<u32> have;
    for (const sw::FashionSlot &s : owned) have.push_back(s.id);
    for (u32 cat = fa::CatFirst; cat <= fa::CatLast; ++cat) {
        const size_t first = ids.size();
        for (const sw::MasterRec &m : master) {
            const sw::TableEntry *e = t.Find(m.id);
            if (fa::CatOfType(m.type) == cat && e != nullptr && !Has(have, m.id)) ids.push_back({m.id, sw::ExtraInt(e, 0), e->name});
        }
        u32 used = 0;
        Process::Read32(inv + 4 + cat * 0x2C + 0xC, used);
        const u32 limit = GameLimit(inv, cat);
        if (ids.size() > first) rooms.push_back({kParts[cat - fa::CatFirst], (u32)(ids.size() - first), limit > used ? limit - used : 0});
    }
    sw::SortByRare(ids);
    return true;
}

void MakeFashion(sw::FashionAccess &acc, const std::vector<sw::GetItem> &ids, u32 level, u32 &made, u32 &failed) {
    for (const sw::GetItem &g : ids) {
        const u32 id = g.id;
        if (!HeapFree()) break;
        if (GameCanGet(id, 1) == 0) continue;
        const u32 h = GameGetItem(id, 1);
        if (h == 0) continue;
        ++made;
        sw::FashionSlot s;
        if (!acc.ReadHandle(h, s)) { ++failed; continue; }
        const sw::FashionSlot base = s;
        s.SetLevel(level);
        if (!acc.Write(s, base)) ++failed;
    }
}

void RunAllFashion() {
    u32 inv = 0, db = 0;
    sw::FashionAccess acc;
    if (!ReadBag(inv, db) || !acc.Refresh()) { MessageBox("セーブを読み込んでから使ってください")(); return; }

    std::vector<sw::GetItem> ids;
    std::vector<sw::GetRoom> rooms;
    if (!ListMissingFashion(acc, inv, ids, rooms)) { MessageBox("防具を読めません\n「3gxを更新」で入れ直してください")(); return; }
    if (!AskGet("全装備入手", "防具", ids, rooms, "fashion_icons.bin", 44)) return;

    u32 made = 0, failed = 0;
    MakeFashion(acc, ids, sFashionLevel, made, failed);
    if (made == 0) { MessageBox("入手できませんでした。\nもう一度実行してください")(); return; }
    ReportAll("防具", made, ids.size(), failed);
}

void GetAllFashion(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    for (;;) {
        const int r = Keyboard("全装備入手", {"実行する", "ぼうぐレベルを変える（今 " + std::to_string(sFashionLevel) + "）"}).Open();
        if (r == 0) RunAllFashion();
        if (r != 1) return;
        const int v = sw::AskFashionLevel("入手する防具のぼうぐレベル");
        if (v == 0) continue;
        sFashionLevel = v;
        AllFashionName(e);
    }
}

// ---- 全部MAX ----
void AllMax(MenuEntry *e) {
    if (!IsSupportedBuild() || !e->IsActivated()) return;
    WriteMoney(item::MoneyMax);
    WriteItems(item::CountMax);
    WriteMaterials(item::CountMax);
    WriteCp(item::CpMax);
}

// ---- 増減命令の差し替え: ⚙️ で「減らない」か「使用後 ○○」を選ぶ ----
struct UseKeep {
    u32 site, orig;
    bool viaB;                  // true = B で飛ぶ（葉関数）、false = BL
    std::vector<u32> useBody;   // 使用後 ○○ のケーブ
    int valueIdx;               // useBody の中の値の位置
    std::vector<u32> keepBody;  // 減らない のケーブ（空なら site に keepDirect を直接書く）
    u32 keepDirect;
    u32 maxV;
    std::string name;           // 「○○使用後」。後ろに設定（減らない / ○○個）を水色で付ける
    u32 useCave = 0, keepCave = 0;
    bool keep = true;           // 起動時は「減らない」
    bool applied = false;
    bool appliedKeep = false;
    u32 preAddr = 0;            // site の前で nop にする命令（0 なら無し）
    std::vector<u32> preOrig;
};

void ApplyUseKeep(UseKeep *u) {
    for (size_t i = 0; i < u->preOrig.size(); ++i) Process::Patch(u->preAddr + i * 4, 0xE1A00000);
    if (u->keep && u->keepBody.empty()) {
        Process::Patch(u->site, u->keepDirect);
    } else {
        const u32 cave = u->keep ? u->keepCave : u->useCave;
        const std::vector<u32> &body = u->keep ? u->keepBody : u->useBody;
        for (size_t i = 0; i < body.size(); ++i) Process::Patch(cave + i * 4, body[i]);
        Process::Patch(u->site, u->viaB ? MakeB(u->site, cave) : MakeBL(u->site, cave));
    }
    u->applied = true;
    u->appliedKeep = u->keep;
}

void UseKeepFunc(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    auto *u = reinterpret_cast<UseKeep *>(e->GetArg());
    if (e->IsActivated()) {
        if (!u->applied || u->appliedKeep != u->keep) ApplyUseKeep(u);
    } else if (u->applied) {
        Process::Patch(u->site, u->orig);
        for (size_t i = 0; i < u->preOrig.size(); ++i) Process::Patch(u->preAddr + i * 4, u->preOrig[i]);
        u->applied = false;
    }
}

void UseKeepName(MenuEntry *e, const UseKeep *u) {
    e->Name() = u->name + Cyan(u->keep ? std::string("減らない") : std::to_string(u->useBody[u->valueIdx]) + "個");
}

void UseKeepMenu(MenuEntry *e) {
    auto *u = reinterpret_cast<UseKeep *>(e->GetArg());
    const u32 cur = u->useBody[u->valueIdx];
    // キーボードの文に「個」を入れない（下の AddItemEntries の注意と同じ理由）
    const std::string title = u->name + "○○";
    Keyboard kb(title, {"減らない", "使用後 この値にする（今 " + std::to_string(cur) + "）"});
    const int r = kb.Open();
    if (r < 0) return;
    if (r == 0) {
        u->keep = true;
    } else {
        u32 v = cur;
        if (!AskNumber(title, u->maxV, v)) return;
        u->useBody[u->valueIdx] = v;
        u->keep = false;
    }
    UseKeepName(e, u);
    SetGearConfigured(e);
    if (e->IsActivated() && IsSupportedBuild()) ApplyUseKeep(u);   // ON 中なら今すぐ切り替え
}

MenuEntry *MakeUseKeep(const std::string &name, u32 site, u32 orig, bool viaB, std::vector<u32> useBody, int valueIdx,
                       std::vector<u32> keepBody, u32 keepDirect, u32 maxV, const std::string &note) {
    auto *u = new UseKeep{site, orig, viaB, std::move(useBody), valueIdx, std::move(keepBody), keepDirect, maxV, name};
    u->useCave = AllocHookCave(u->useBody.size() * 4);
    if (!u->keepBody.empty()) u->keepCave = AllocHookCave(u->keepBody.size() * 4);
    MenuEntry *e = AsGearCheck(new MenuEntry(name, UseKeepFunc, UseKeepMenu, note));
    e->SetArg(u);
    UseKeepName(e, u);
    return e;
}

} // namespace

// 説明文（note）の注意: CTRPF 0.7.4 の折り返し（TextBox::_GetTextInfos）は、改行か空白の手前までの幅が枠とぴったり同じだと、
// 同じ行を足し続けてメモリを使い切る（エミュレーターで再現）。以前、実機で「個数」を含む 4 項目が落ちたのも、これだと思われる。
// 文字の種類は関係ない。1 行を枠（全角 約25字）より十分短くするか、改行を入れない
void AddItemEntries(CTRPluginFramework::MenuFolder *f) {
    *f += new MenuEntry("全部MAX", AllMax, "ギラン 99999999・全アイテム 999・全素材 999・CP 999999 を書き続ける");

    // ---- ギラン ----
    *f += MakeValueEntry("ギラン数変更", WriteMoney, item::MoneyMax, item::MoneyMax, "", "ON の間この額にする。額は歯車から");
    *f += MakeUseKeep("ギラン使用後", item::MoneySite, item::MoneyOrig, false,
                      {0xE59F1004,            // ldr  r1,[pc,#4]   増減のかわりに設定値
                       0xE1B01001,            // movs r1,r1        後の bmi 用にフラグを立てる（元は adds）
                       0xE12FFF1E,            // bx   lr
                       item::MoneyMax},
                      3,
                      {0xE3510000,            // cmp   r1,#0
                       0xB3A01000,            // movlt r1,#0       減る分は 0 にする
                       0xE0911002,            // adds  r1,r1,r2    元の命令
                       0xE12FFF1E},           // bx    lr
                      0, item::MoneyMax,
                      "歯車で選ぶ:\n・減らない: 増える分はそのまま、減る分は無視\n・使用後: 増減したあと、この額になる");

    // ---- アイテム / 素材 ----
    *f += MakeValueEntry("全アイテム数変更", WriteItems, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    *f += MakeValueEntry("全素材数変更", WriteMaterials, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    MenuEntry *itemUse = MakeUseKeep("アイテム使用後", item::ItemSite, item::ItemOrig, false,
                      {0xE59F1000,            // ldr r1,[pc,#0]    使った後の個数 = 設定値
                       0xE12FFF1E,            // bx  lr
                       item::CountMax},
                      2,
                      {}, 0xE1A01001,         // 減らない: site を mov r1,r1 に
                      item::CountMax,
                      "歯車で選ぶ:\n・減らない: 使っても減らない\n・使用後: 使ったあとこの値になる");
    {
        auto *u = reinterpret_cast<UseKeep *>(itemUse->GetArg());
        u->preAddr = item::ItemPre;
        u->preOrig = {0x91C080B8, 0x9A000007};   // strhls r8,[r0,#8] / bls 0x515204
    }
    *f += itemUse;

    // ---- カルボナーラポイント ----
    *f += MakeValueEntry("カルボナーラポイント(CP)変更", WriteCp, item::CpMax, item::CpMax, "", "ON の間この CP にする。値は歯車から");
    MenuEntry *cp = MakeUseKeep("カルボナーラポイント使用後", item::CpSite, item::CpOrig, true,
                      {0xE59F2004,            // ldr  r2,[pc,#4]   増減後の CP = 設定値
                       0xE1B02002,            // movs r2,r2        後の movmi / bmi 用（元は adds）
                       0,                     // b    0x3F5948（下で埋める）
                       item::CpMax},
                      3,
                      {0xE3510000,            // cmp   r1,#0
                       0xB3A01000,            // movlt r1,#0
                       0xE0922001,            // adds  r2,r2,r1   元の命令
                       0},                    // b     0x3F5948（下で埋める）
                      0, item::CpMax,
                      "歯車で選ぶ:\n・減らない: 増える分はそのまま、減る分は無視\n・使用後: 増減したあと、この値になる");
    {
        auto *u = reinterpret_cast<UseKeep *>(cp->GetArg());
        u->useBody[2] = MakeB(u->useCave + 8, item::CpResume);
        u->keepBody[3] = MakeB(u->keepCave + 12, item::CpResume);
    }
    *f += cp;

    // ---- 強制入手（押すと 1 回だけ実行） ----
    MenuFolder *get = new MenuFolder("強制入手");
    *get += new MenuEntry("全アイテム・全素材入手", nullptr, GetAllItems, "持っていない物も全部入手する。いくつにするかは実行するときに入力");
    *get += new MenuEntry("だいじなもの全部入手", nullptr, GetAllKeyItems, "持っていない物を1つずつ入手する。没データは入れない");
    *f += get;
}

// ---- ストーリースキップの画面（StoryMenu.cpp）から。確認は出さない ----
bool BagReady() {
    u32 inv = 0, db = 0;
    return ReadBag(inv, db) && ReadObj(SnackGlobal) && ReadObj(PartyGlobal) && ReadObj(CharaGlobal) && HeapFree();
}

GiveResult GiveAll(GiveKind kind, u32 value) {
    GiveResult r;
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) return r;
    if (kind == GiveKind::Item) {
        u32 made[2];
        MakeAllItems(inv, db, value, made);
        WriteMoney(item::MoneyMax);
        WriteCp(item::CpMax);
        r.made = r.total = made[0] + made[1] + MakeAllKeyItems(inv, db);
        r.ok = true;
        return r;
    }
    std::vector<sw::GetItem> ids;
    // 空きが足りない時に話の物が漏れないよう、先に渡す
    const auto storyFirst = [&ids] { std::stable_partition(ids.begin(), ids.end(), [](const sw::GetItem &g) { return StoryVariant(g.id) >= 0; }); };
    if (kind == GiveKind::Jara) {
        sw::JaraAccess acc;
        if (!acc.Refresh() || !ListMissingJara(acc, ids)) return r;
        storyFirst();
        MakeJara(acc, ids, value, r.made, r.failed);
    } else if (kind == GiveKind::Snack) {
        sw::SnackAccess acc;
        std::vector<u32> bosses;
        if (!acc.Refresh() || !ListMissingSnack(acc, ids, bosses)) return r;
        ids.erase(std::remove_if(ids.begin(), ids.end(), [&](const sw::GetItem &g) { return Has(bosses, g.id); }), ids.end());   // ボスは入れない
        storyFirst();
        MakeSnack(acc, ReadObj(PartyGlobal), ids, value, r.made, r.failed, true);
    } else {
        sw::FashionAccess acc;
        std::vector<sw::GetRoom> rooms;
        if (!acc.Refresh() || !ListMissingFashion(acc, inv, ids, rooms)) return r;
        storyFirst();
        MakeFashion(acc, ids, value, r.made, r.failed);
    }
    r.ok = true;
    r.total = ids.size();
    return r;
}

// 「ジャラ」「スナック」フォルダの歯車（⚙️）の項目
MenuEntry *CreateGetJaraEntry() {
    return new MenuEntry("指定ジャラ入手", nullptr, GetJara,
                         "一覧から選んだジャラ・ドリンク・コロンを手持ちに追加する。Bで閉じるまで続けて選べる");
}

MenuEntry *CreateGetSnackEntry() {
    return new MenuEntry("指定スナック入手", nullptr, GetSnack,
                         "一覧から選んだスナックを手持ちに追加する（ボスも）。Bで閉じるまで続けて選べる。\n"
                         "ボスは「設定」の「ボス技・ボススナック保存」がONの間だけ残る（入手すると自動でON）");
}

MenuEntry *CreateGetAllJaraEntry() {
    MenuEntry *e = new MenuEntry("全ジャラ入手", nullptr, GetAllJara,
                                 "持っていないジャラを\n1個ずつ入手します。\n実行すると一覧が出ます。");
    AllJaraName(e);
    return e;
}

MenuEntry *CreateGetFashionEntry() {
    return new MenuEntry("指定服入手", nullptr, GetFashion,
                         "一覧から選んだ服を1つ入手します。\nBで閉じるまで続けて選べます。");
}

MenuEntry *CreateGetAllFashionEntry() {
    MenuEntry *e = new MenuEntry("全装備入手", nullptr, GetAllFashion,
                                 "持っていないあたま・からだ・\nアクセサリーを1つずつ入手します。\n"
                                 "数字はぼうぐレベル（1〜5）です。\n"
                                 "実行すると一覧が出ます。");
    AllFashionName(e);
    return e;
}

MenuEntry *CreateGetAllSnackEntry() {
    MenuEntry *e = new MenuEntry("全スナック入手", nullptr, GetAllSnack,
                                 "持っていないスナックを\n1体ずつ入手します。\nボスを入れるかは実行する時に選べます。");
    AllSnackName(e);
    return e;
}

} // namespace SW
