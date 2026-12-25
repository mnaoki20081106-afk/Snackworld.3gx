// C++20 / Items.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — アイテムフォルダ
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include "MenuStyle.hpp"
#include "Editor.hpp"
#include "JaraEditor.hpp"
#include "SnackEditor.hpp"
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
    SetEntrySuffix(e, std::to_string(a->value) + a->unit);
    SetGearConfigured(e);
}

MenuEntry *MakeValueEntry(const std::string &name, void (*write)(u32), u32 def, u32 maxV, const std::string &unit,
                          const std::string &note) {
    MenuEntry *e = AsGearCheck(new MenuEntry(name, ValueFunc, ValueMenu, note));
    e->SetArg(new ValueArg{write, def, maxV, name, unit});
    SetEntrySuffix(e, std::to_string(def) + unit);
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

void GetAllItems(MenuEntry *e) {
    if (!IsSupportedBuild()) return;
    static u32 sCount = item::CountMax;
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) { MessageBox("セーブを読み込んでから使ってください")(); return; }
    if (!AskNumber("全アイテム・全素材をいくつにするか", item::CountMax, sCount)) return;
    if (sCount == 0) sCount = 1;
    u32 made[2];
    for (u32 k = 0; k < 2; ++k) {   // 0 = 消費（db+0x98）、1 = 素材（db+0xB4）
        const u32 cat = inv + 4 + k * 0x2C;
        made[k] = AddMissing(cat, db + 0x98 + k * 0x1C, 0x28, false, [&](u32 id) { return GameAdd(cat, id, 1) != 0; });
        WriteCounts(k, sCount);
    }
    SetEntrySuffix(e, std::to_string(sCount) + "個");
    MessageBox(Utils::Format("新しく入手: アイテム %u 種類・素材 %u 種類\n全部 %u にしました",
                             (unsigned)made[0], (unsigned)made[1], (unsigned)sCount))();
}

void GetAllKeyItems(MenuEntry *) {
    if (!IsSupportedBuild()) return;
    u32 inv = 0, db = 0;
    if (!ReadBag(inv, db)) { MessageBox("セーブを読み込んでから使ってください")(); return; }
    const u32 cat = inv + 4 + 6 * 0x2C;
    const u32 made = AddMissing(cat, db + 0xD0, 0x24, true, [&](u32 id) {
        for (u32 b : kUnusedKeyItems)
            if (b == id) return false;
        return GameAddCat(cat, 6, id, 1, 0) != 0;
    });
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

// 仲間にできる印が無い種類: 0x3DEDE8 の中と同じ順に、作る → 一覧に入れる → 仕上げ
u32 MakeSnack(u32 box, u32 party, u32 id, SnackOpt *opt) {
    u32 h = 0;
    if (reinterpret_cast<u32 (*)(u32, u32 *, u32, u32, u32)>(0x0044694C)(box, &h, SnackCat, id, 0) == 0) return 0;
    if (reinterpret_cast<u32 (*)(u32, u32, SnackOpt *)>(0x0052239C)(party, h, opt) == 0) {
        reinterpret_cast<void (*)(u32, u32)>(0x00444B04)(box, h);   // 入らなければ消す
        return 0;
    }
    reinterpret_cast<u32 (*)(u32, u32)>(0x00445924)(box, h);
    reinterpret_cast<void (*)(u32, u32, u32)>(0x004447E4)(box, h, 1);
    const u32 order = reinterpret_cast<u32 (*)(u32)>(0x004495C4)(party);   // 入手順
    reinterpret_cast<void (*)(u32, u32, u32)>(0x00444CCC)(box, h, order);
    // レベルは主役のスナック（チャップ）に合わせる（0x3DF2A8）
    const u32 lead = reinterpret_cast<u32 (*)(u32)>(0x0015912C)(party);
    const u32 obj  = reinterpret_cast<u32 (*)(u32, u32)>(0x001685FC)(box, lead);
    if (obj != 0) {
        const u32 vt  = *reinterpret_cast<const u32 *>(obj);
        const u32 rec = reinterpret_cast<u32 (*)(u32)>(*reinterpret_cast<const u32 *>(vt + 0x88))(obj);
        const u32 lv  = rec != 0 ? *reinterpret_cast<const u8 *>(rec + 0xA) : 1;
        reinterpret_cast<void (*)(u32, u32, u32)>(0x004468D8)(box, h, lv);
    }
    return h;
}

// ゲームのメモリ管理が使用中のところで止まっていたら、呼ぶと固まる。[[0x80474C]+0x58] > 0 が空いている印
bool HeapFree() {
    u32 heap = 0, lock = 0;
    return Process::Read32(0x0080474C, heap) && heap != 0 && Process::Read32(heap + 0x58, lock) && static_cast<s32>(lock) > 0;
}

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
    const u32 h = GameCanBe(id, SnackCat) != 0 ? GameGetSnack(SnackCat, id, &opt) : MakeSnack(box, party, id, &opt);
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
    std::string title, unit;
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

void UseKeepSuffix(MenuEntry *e, const UseKeep *u) {
    SetEntrySuffix(e, u->keep ? std::string("減らない") : "使用後 " + std::to_string(u->useBody[u->valueIdx]) + u->unit);
}

void UseKeepMenu(MenuEntry *e) {
    auto *u = reinterpret_cast<UseKeep *>(e->GetArg());
    const u32 cur = u->useBody[u->valueIdx];
    // キーボードの文に「個」を入れない（下の AddItemEntries の注意と同じ理由）
    Keyboard kb(u->title, {"減らない", "使用後 この値にする（今 " + std::to_string(cur) + "）"});
    const int r = kb.Open();
    if (r < 0) return;
    if (r == 0) {
        u->keep = true;
    } else {
        u32 v = cur;
        if (!AskNumber(u->title, u->maxV, v)) return;
        u->useBody[u->valueIdx] = v;
        u->keep = false;
    }
    UseKeepSuffix(e, u);
    SetGearConfigured(e);
    if (e->IsActivated() && IsSupportedBuild()) ApplyUseKeep(u);   // ON 中なら今すぐ切り替え
}

MenuEntry *MakeUseKeep(const std::string &name, u32 site, u32 orig, bool viaB, std::vector<u32> useBody, int valueIdx,
                       std::vector<u32> keepBody, u32 keepDirect, u32 maxV, const std::string &unit, const std::string &note) {
    std::string title = name;   // キーボードの文に「個」を入れない
    for (size_t p; (p = title.find("個")) != std::string::npos;) title.erase(p, std::string("個").size());
    auto *u = new UseKeep{site, orig, viaB, std::move(useBody), valueIdx, std::move(keepBody), keepDirect, maxV, title, unit};
    u->useCave = AllocHookCave(u->useBody.size() * 4);
    if (!u->keepBody.empty()) u->keepCave = AllocHookCave(u->keepBody.size() * 4);
    MenuEntry *e = AsGearCheck(new MenuEntry(name, UseKeepFunc, UseKeepMenu, note));
    e->SetArg(u);
    UseKeepSuffix(e, u);
    return e;
}

} // namespace

// 説明文（note）に「個」「数」を入れない: CTRPF 0.7.4 の説明文の折り返し（TextBox::_GetTextInfos）が、「個」を含む説明文で
// メモリを使い切って abort する（実機: 説明文に「個数」がある 4 項目だけ、カーソルを合わせると毎回落ちた）。
// 名前の「個」（一覧の描画）は問題ない
void AddItemEntries(CTRPluginFramework::MenuFolder *f) {
    *f += new MenuEntry("全部MAX", AllMax, "ギラン 99999999・全アイテム 999・全素材 999・CP 999999 を書き続ける");

    // ---- ギラン ----
    *f += MakeValueEntry("ギラン数変更", WriteMoney, item::MoneyMax, item::MoneyMax, "", "ON の間この額にする。額は歯車から");
    *f += MakeUseKeep("ギラン使用後○○", item::MoneySite, item::MoneyOrig, false,
                      {0xE59F1004,            // ldr  r1,[pc,#4]   増減のかわりに設定値
                       0xE1B01001,            // movs r1,r1        後の bmi 用にフラグを立てる（元は adds）
                       0xE12FFF1E,            // bx   lr
                       item::MoneyMax},
                      3,
                      {0xE3510000,            // cmp   r1,#0
                       0xB3A01000,            // movlt r1,#0       減る分は 0 にする
                       0xE0911002,            // adds  r1,r1,r2    元の命令
                       0xE12FFF1E},           // bx    lr
                      0, item::MoneyMax, "",
                      "歯車で選ぶ:\n・減らない: 増える分はそのまま、減る分は無視\n・使用後: 増減したあと、この額になる");

    // ---- アイテム / 素材 ----
    *f += MakeValueEntry("全アイテム数変更", WriteItems, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    *f += MakeValueEntry("全素材数変更", WriteMaterials, 99, item::CountMax, "個", "ON の間この値にする。値は歯車から");
    MenuEntry *itemUse = MakeUseKeep("アイテム使用後○○個", item::ItemSite, item::ItemOrig, false,
                      {0xE59F1000,            // ldr r1,[pc,#0]    使った後の個数 = 設定値
                       0xE12FFF1E,            // bx  lr
                       item::CountMax},
                      2,
                      {}, 0xE1A01001,         // 減らない: site を mov r1,r1 に
                      item::CountMax, "個",
                      "歯車で選ぶ:\n・減らない: 使っても減らない\n・使用後: 使ったあとこの値になる");
    {
        auto *u = reinterpret_cast<UseKeep *>(itemUse->GetArg());
        u->preAddr = item::ItemPre;
        u->preOrig = {0x91C080B8, 0x9A000007};   // strhls r8,[r0,#8] / bls 0x515204
    }
    *f += itemUse;

    // ---- カルボナーラポイント ----
    *f += MakeValueEntry("カルボナーラポイント(CP)変更", WriteCp, item::CpMax, item::CpMax, "", "ON の間この CP にする。値は歯車から");
    MenuEntry *cp = MakeUseKeep("カルボナーラポイント使用後○○", item::CpSite, item::CpOrig, true,
                      {0xE59F2004,            // ldr  r2,[pc,#4]   増減後の CP = 設定値
                       0xE1B02002,            // movs r2,r2        後の movmi / bmi 用（元は adds）
                       0,                     // b    0x3F5948（下で埋める）
                       item::CpMax},
                      3,
                      {0xE3510000,            // cmp   r1,#0
                       0xB3A01000,            // movlt r1,#0
                       0xE0922001,            // adds  r2,r2,r1   元の命令
                       0},                    // b     0x3F5948（下で埋める）
                      0, item::CpMax, "",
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
    *get += new MenuEntry("ジャラ入手", nullptr, GetJara,
                          "一覧から選んだジャラ・ドリンク・コロンを手持ちに追加する。Bで閉じるまで続けて選べる");
    *get += new MenuEntry("スナック入手", nullptr, GetSnack,
                          "一覧から選んだスナックを手持ちに追加する。Bで閉じるまで続けて選べる");
    *f += get;
}

} // namespace SW
