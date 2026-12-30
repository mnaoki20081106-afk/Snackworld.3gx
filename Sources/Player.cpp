// C++20 / Player.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — プレイヤー
// 値はどれもゲーム自身の関数か、ゲームが保存する場所（セーブの元）に書く。場所は docs/SnackWorld_RE_notes.md
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include "Player.hpp"
#include <cstring>
#include <string>

namespace SW {
using namespace CTRPluginFramework;

namespace {

constexpr u32 PlayerVtable = 0x007DEE9C;
constexpr u32 PageGlobal   = 0x00804D28;   // なかよしブック・Tランク・スナペディアの集計
constexpr u32 BaseGlobal   = 0x00804CF8;   // 遊んだ時間の元
constexpr u32 FlagGlobal   = 0x00804CF0;   // 記録のビット
constexpr u32 CharaGlobal  = 0x00804D70;   // キャラのマスター
constexpr u32 ItemGlobal   = 0x00804D98;   // アイテムのマスター
constexpr u32 TitleGlobal  = 0x00804E80;   // 称号の表
constexpr u32 FlagNames    = 0x00804DA8;   // フラグの名前の表（0x3F0B84 / 0x3F0804 が使う）
constexpr u32 LooksGlobal  = 0x00804EF8;   // 見た目チェンジの部品の表
constexpr u32 HumanGlobal  = 0x00804D78;   // 人間性の表
constexpr u32 PartyGlobal  = 0x00804CD8;
constexpr u32 PoolGlobal   = 0x00804CD0;
constexpr u32 FrameNow     = 0x00804854;   // 60 で 1 秒

template <class R, class... A> R Call(u32 fn, A... a) { return reinterpret_cast<R (*)(A...)>(fn)(a...); }

bool HeapPtr(u32 p) { return p >= 0x08000000 && p < 0x40000000 && (p & 3) == 0; }
u8  R8(u32 a)  { u8 v = 0;  Process::Read8(a, v);  return v; }
u16 R16(u32 a) { u16 v = 0; Process::Read16(a, v); return v; }
u32 R32(u32 a) { u32 v = 0; Process::Read32(a, v); return v; }

// [[g]+0x10]。無ければ 0（ゲームの関数は [g] = 0 だと止まるので、呼ぶ前に必ず見る）
u32 Obj(u32 g) {
    const u32 a = R32(g);
    if (!HeapPtr(a)) return 0;
    const u32 b = R32(a + 0x10);
    return HeapPtr(b) ? b : 0;
}

// プレイヤーの物体。セーブを読み込む前は 0
u32 PlayerObj() {
    if (!IsSupportedBuild() || !Obj(PartyGlobal) || !Obj(PoolGlobal)) return 0;
    const u32 h = Call<u32>(0x00166A20);
    if (h == 0) return 0;
    const u32 o = Call<u32>(0x003DB298, h);
    if (!HeapPtr(o) || R32(o) != PlayerVtable || !(R8(o + 0x1B) & 1)) return 0;
    const u32 lv = R8(o + 0x0E);
    return lv >= 1 && lv <= 200 ? o : 0;
}

// 自分のページ。セーブを読み込む前は 0
u32 Page() {
    const u32 r = Obj(PageGlobal);
    return r && R32(r + 4) != 0 && PlayerObj() ? r : 0;
}

// ゲームのメモリ管理が使用中でない
bool HeapFree() {
    const u32 heap = R32(0x0080474C);
    return HeapPtr(heap) && static_cast<s32>(R32(heap + 0x58)) > 0;
}

void Say(const std::string &s) { MessageBox box(s); box(); }
const char *const kNoSave = "セーブを読み込んでから使ってください";

bool Ask(const std::string &title, u32 minV, u32 maxV, u32 &v) {
    Keyboard kb(title + "（" + std::to_string(minV) + "〜" + std::to_string(maxV) + "）");
    kb.IsHexadecimal(false);
    u32 x = v;
    if (kb.Open(x, v) < 0) return false;
    v = x < minV ? minV : x > maxV ? maxV : x;
    return true;
}

// ---- 名前・ひとことコメント ----
// UTF-8 の文字数。壊れた並び・制御文字・ゲームの書式に使われる文字（% は sprintf の書式、< > は色のタグ）があれば -1
int CountChars(const std::string &s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); ++n) {
        const u8 c = static_cast<u8>(s[i]);
        if (c < 0x20 || c == 0x7F || c == '%' || c == '<' || c == '>') return -1;
        const size_t len = c < 0x80 ? 1 : (c >= 0xC2 && c < 0xE0) ? 2 : (c >> 4) == 14 ? 3 : 0;   // 4 バイト文字（絵文字）は不可
        if (len == 0 || i + len > s.size()) return -1;
        for (size_t k = 1; k < len; ++k)
            if ((static_cast<u8>(s[i + k]) & 0xC0) != 0x80) return -1;
        i += len;
    }
    return n;
}

bool Blank(std::string s) {
    for (size_t p; (p = s.find("\u3000")) != std::string::npos;) s.erase(p, 3);
    return s.find_first_not_of(' ') == std::string::npos;
}

// 名前の枠は G+0xA8 の 0x1A バイト（終端込み。セーブも通信も同じ大きさで写し、+0xC4 は遊んだ時間の元）。
// 通信の表示だけは 24 バイトで切るので 24 バイトまで。UTF-8 なので全角は 3、半角英数は 1 バイト
constexpr u32 kNameBytes = 24;

// 決定した時に長すぎれば、入力を残したままキーボードに出す
bool NameFits(const void *input, std::string &error) {
    const size_t n = static_cast<const std::string *>(input)->size();
    if (n <= kNameBytes) return true;
    error = "長すぎます（全角3・半角1で数えて " + std::to_string(n) + "/" + std::to_string(kNameBytes) + "）";
    return false;
}

// addr の文字列（size バイト、終端込み）を入力した物に替える。余りは 0 で埋める
// fits があれば、長さはそれで決める（maxChars は打てる文字数の上限）
void EditText(const std::string &title, u32 addr, u32 size, int maxChars, bool allowEmpty,
              const std::string &limit, bool (*fits)(const void *, std::string &) = nullptr) {
    char buf[0x40] = {};
    if (size > sizeof(buf) || !Process::CopyMemory(buf, reinterpret_cast<const void *>(addr), size)) return Say("読み込めませんでした");
    if (buf[size - 1] != 0) return Say("文字の場所が想定と違うので、何も変えていません");
    const std::string now = buf;
    Keyboard kb(title + "（" + limit + "まで）\n今: " + now);
    kb.SetMaxLength(maxChars);                     // 自作キーボードは文字数で数える
    if (fits) kb.SetCompareCallback(fits);
    std::string s = now;
    if (kb.Open(s, now) < 0) return;
    const int n = CountChars(s);
    if (n < 0) return Say("使えない文字があります（% < > 絵文字など）\n何も変えていません");
    if (n > maxChars || s.size() >= size) return Say("長すぎます（" + limit + "まで）\n何も変えていません");
    if (!allowEmpty && Blank(s)) return Say("空の名前にはできません");
    std::memset(buf, 0, sizeof(buf));
    std::memcpy(buf, s.data(), s.size());
    if (!Process::CopyMemory(reinterpret_cast<void *>(addr), buf, size)) return Say("書き込めませんでした");
    Say(title + "を変更しました\n" + s + "\nゲームの中でセーブすると残ります");
}

void PlayerNameMenu(MenuEntry *) {
    const u32 g = Obj(BaseGlobal);
    if (!Page() || !g) return Say(kNoSave);
    if (GetBattleManager()) return Say("ダンジョンの外で使ってください");
    if (R32(g) != 0x007DEBFC) return Say("名前の場所が想定と違うので、何も変えていません");
    EditText("名前", g + 0xA8, 0x1A, kNameBytes, false, "全角8文字・半角24文字", NameFits);
}

void CommentMenu(MenuEntry *) {
    const u32 r = Page();
    if (!r) return Say(kNoSave);
    if (R32(r) != 0x007E4878) return Say("コメントの場所が想定と違うので、何も変えていません");
    EditText("ひとことコメント", r + 0xC, 0x2C, 14, true, "14文字");
}

// ---- レベル ----
bool SetLevel(u32 lv) {
    const u32 o = PlayerObj();
    if (!o || !Obj(PageGlobal) || !Obj(HumanGlobal)) return false;
    Process::Write32(o + 0x1C, 0);                 // 今のレベルの中の経験値。残すと新しいレベルの必要量を超えることがある
    Call<void>(0x003DA5B8, o, lv);                 // HP などの計算と、編成の写しまでやる
    Call<void>(0x00462728);                        // なかよしブックの写し
    return R8(o + 0x0E) == lv;
}

void LevelMenu(MenuEntry *e) {
    static u32 sLv = 200;
    if (!PlayerObj()) return Say(kNoSave);
    if (GetBattleManager()) return Say("ダンジョンの外で使ってください");
    if (!Obj(PageGlobal) || !Obj(HumanGlobal) || !HeapFree()) return Say("ゲームが処理中でした。もう一度実行してください");
    if (!Ask("プレイヤーLv", 1, 200, sLv)) return;
    if (!SetLevel(sLv)) return Say("変更できませんでした");
    SetEntrySuffix(e, Cyan(std::to_string(sLv)));
    Say("プレイヤーLvを " + std::to_string(sLv) + " にしました");
}

// ---- Tランク ----
bool SetTRank(u32 rank) {
    const u32 r = Page();
    if (!r) return false;
    Process::Write16(r + 0x20DA, 0);               // ランクの中のポイント
    Process::Write8(r + 0x47, 0);                  // ゲージ
    Call<void>(0x0045F700, rank);
    return R16(r + 0x3E) == rank;
}

void TRankMenu(MenuEntry *e) {
    static u32 sRank = 999;
    if (!Page()) return Say(kNoSave);
    if (GetBattleManager()) return Say("ダンジョンの外で使ってください");
    if (!Ask("Tランク", 0, 999, sRank)) return;
    if (!SetTRank(sRank)) return Say("変更できませんでした");
    SetEntrySuffix(e, Cyan(std::to_string(sRank)));
    Say("Tランクを " + std::to_string(sRank) + " にしました");
}

// ---- 人間性（7 項目とも同じレベルにする） ----
// 変わった項目の数（7 = 全部）。表が想定と違えば -1 で、何も変えない
int SetHumanity(u32 lv) {
    const u32 o = PlayerObj(), p = Obj(HumanGlobal);
    if (!o || !p) return -1;
    // レベル L に要るポイント = 表の 0〜L 行目の +1 の合計
    const u32 rows = R16(p + 0x8C), t = R32(p + 0x90), cap = R8(p + 0x94);
    u32 pts = 0;
    if (HeapPtr(t) && rows > lv)
        for (u32 i = 0; i <= lv; ++i) pts += R8(t + i * 0x20 + 1);
    if (!HeapPtr(t) || rows <= lv || pts > cap) return -1;
    for (u32 i = 0; i < 7; ++i) Call<void>(0x003D9FF4, o, i, pts);
    u32 used = 0;
    int ok = 0;
    for (u32 i = 0; i < 6; ++i) used += R8(o + 0x14 + i);   // 残りポイントの上限には先頭の 6 項目だけが入る
    const u32 room = cap * 6 > used ? cap * 6 - used : 0;
    if (R16(o + 0x24) > room) Process::Write16(o + 0x24, static_cast<u16>(room));
    const u32 h = Call<u32>(0x00166A20);
    for (u32 i = 0; i < 7; ++i) ok += (Call<u32>(0x003DBADC, h, i) & 0xFF) == lv;
    return ok;
}

void HumanityMenu(MenuEntry *e) {
    static u32 sLv = 5;
    if (!PlayerObj() || !Obj(HumanGlobal)) return Say(kNoSave);
    if (GetBattleManager()) return Say("ダンジョンの外で使ってください");
    if (!HeapFree()) return Say("ゲームが処理中でした。もう一度実行してください");
    if (!Ask("全人間性レベル", 0, 5, sLv)) return;
    const int ok = SetHumanity(sLv);
    if (ok < 0) return Say("人間性の表が想定と違うので、何も変えていません");
    SetEntrySuffix(e, Cyan(std::to_string(sLv)));
    Say(ok == 7 ? "7項目の人間性レベルを " + std::to_string(sLv) + " にしました"
                : Utils::Format("7項目のうち %u 項目を変更しました", (unsigned)ok));
}

// ---- なかよしブックの数（ON の間、書き続ける） ----
constexpr u32 kPassed = 0x54, kCleared = 0x40, kLiked = 0x42;
struct CountArg {
    u32 off;            // ページ管理からの位置（u16）
    u32 value;
    bool set;           // この起動で数を入力したか
    std::string title;
};

void CountMenu(MenuEntry *e) {
    auto *a = reinterpret_cast<CountArg *>(e->GetArg());
    if (!Ask(a->title, 0, 9999, a->value)) return;
    a->set = true;
    SetEntrySuffix(e, Cyan(std::to_string(a->value)));
}

void CountFunc(MenuEntry *e) {
    if (!e->IsActivated()) return;
    auto *a = reinterpret_cast<CountArg *>(e->GetArg());
    const u32 r = Page();
    if (!a->set) {
        // 前回 ON の読み込み（セーブの読み込み前）では数が分からないので、書かずに OFF へ戻す。遊んでいる時に ON にしたら数を聞く
        if (r) CountMenu(e);
        if (!a->set) { e->Disable(); return; }
    }
    if (r && R16(r + a->off) != a->value) Process::Write16(r + a->off, static_cast<u16>(a->value));
}

MenuEntry *MakeCount(const std::string &name, const std::string &title, u32 off) {
    MenuEntry *e = new MenuEntry(name, CountFunc, CountMenu,
                                 "ONにすると数を入力（0〜9999）。\nONの間その数のまま。数は歯車から変えられる");
    e->SetArg(new CountArg{off, 9999, false, title});
    SetEntrySuffix(e, Cyan("9999"));
    return e;
}

// ---- 遊んだ時間 ----
// 遊んだ秒 = (今のフレーム - [G+0xC4]) / 60。ページの +8 は写しで、開くたびに計算し直される
void PlayTimeMenu(MenuEntry *) {
    static u32 sH = 999, sM = 59;
    const u32 r = Page(), g = Obj(BaseGlobal);
    if (!r || !g) return Say(kNoSave);
    if (!Ask("遊んだ時間: 時間", 0, 999, sH) || !Ask("遊んだ時間: 分", 0, 99, sM)) return;
    constexpr u32 kMax = 3599999;                  // ゲームの上限 999:59:59
    u32 s = sH * 3600 + sM * 60;
    if (s > kMax) s = kMax;
    const u32 now = R32(FrameNow);
    u32 old = (now - R32(g + 0xC4)) / 60;
    if (old > kMax) old = kMax;
    Process::Write32(g + 0xC4, now - s * 60);
    Process::Write32(g + 0xC8, now);
    Process::Write32(g + 0x17C, R32(g + 0x17C) + s - old);   // 1 日の切り替えの基準も同じだけずらす
    Process::Write32(r + 8, s);
    Say(Utils::Format("遊んだ時間を %u時間%02u分 にしました", (unsigned)(s / 3600), (unsigned)(s / 60 % 60)));
}

// ---- スナペディア ----
struct Table { u32 ptr, count, stride; };

bool ReadTable(u32 base, u32 ptrOff, u32 countOff, u32 stride, Table &t) {
    t = {R32(base + ptrOff), R16(base + countOff), stride};
    return t.count == 0 || (HeapPtr(t.ptr) && t.count < 0x800);
}

// 図鑑に数える物を全部回す。fn(record, 番号, 種類)
template <class F> bool EachChara(u32 cb, F fn) {
    static const u32 kT[2][3] = {{0x14, 0x22, 0x20}, {0x30, 0x3E, 0x28}};
    for (const auto &k : kT) {
        Table t;
        if (!ReadTable(cb, k[0], k[1], k[2], t)) return false;
        for (u32 i = 0; i < t.count; ++i) {
            const u32 rec = t.ptr + i * t.stride, no = R16(rec + 0x18), type = R8(rec + 0x1C);
            if (no != 0 && no < 0x400 && R16(rec + 0x1A) != 0 && type >= 1 && type <= 3) fn(rec, no, type);
        }
    }
    return true;
}
template <class F> bool EachItem(u32 im, F fn) {
    static const u32 kT[5][4] = {{0x0C, 0x1A, 0x50, 0x0A}, {0x28, 0x36, 0x48, 0x14}, {0x44, 0x52, 0x48, 0x1E},
                                 {0x60, 0x6E, 0x40, 0x28}, {0x7C, 0x8A, 0x48, 0x32}};
    for (const auto &k : kT) {
        Table t;
        if (!ReadTable(im, k[0], k[1], k[2], t)) return false;
        for (u32 i = 0; i < t.count; ++i) {
            const u32 rec = t.ptr + i * t.stride, no = R16(rec + 0xE);
            if (no != 0 && no < 0x500 && R16(rec + 0x2A) != 0) fn(rec, no, k[3] == 0x0A || k[3] == 0x32);
        }
    }
    return true;
}

// 出す文を返す。done = 全部登録できた
std::string RegisterSnapedia(bool &done) {
    done = false;
    const u32 r = Page(), fm = Obj(FlagGlobal), cb = Obj(CharaGlobal), im = Obj(ItemGlobal);
    if (!r || !fm || !cb || !im || !Obj(TitleGlobal) || !Obj(FlagNames)) return kNoSave;
    // 書く前に、数えた件数がゲームの作った合計と同じか確かめる
    u32 n[4] = {};   // モンスター、人物、ジャラ、ファッション
    const u32 want[4] = {R16(cb + 0x4C), R16(cb + 0x4E), R16(im + 0x1E4), R16(im + 0x1E6)};
    const bool ok = EachChara(cb, [&](u32, u32, u32 type) { ++n[type == 1]; }) &&
                    EachItem(im, [&](u32, u32, bool jara) { ++n[jara ? 2 : 3]; });
    bool same = ok;
    for (u32 i = 0; i < 4; ++i) same = same && n[i] == want[i] && n[i] != 0;
    if (!same)
        return Utils::Format("図鑑の表が想定と違うので、何も変えていません\n%u/%u %u/%u %u/%u %u/%u", (unsigned)n[0], (unsigned)want[0],
                             (unsigned)n[1], (unsigned)want[1], (unsigned)n[2], (unsigned)want[2], (unsigned)n[3], (unsigned)want[3]);
    EachChara(cb, [](u32, u32 no, u32 type) {
        if (Call<u32>(0x003F0F44, no)) return;
        Call<void>(0x003F2310, no, type);
        Call<void>(0x003F1294, no, 3, 0);          // NEW を消す
    });
    EachItem(im, [](u32 rec, u32 no, bool) {
        if (Call<u32>(0x003F13B8, no)) return;
        Call<u32>(0x00679498, R32(rec), 1);        // 入手済みの記録だけ。アイテムは増えない
        Call<void>(0x003F16FC, no, 3, 0);
        Call<void>(0x003F2FB4, no, 3, 0);
    });
    // 全部付いたので、集計（セーブに入っている写し）を合計に合わせてから収集率を計算
    Process::Write16(r + 0x4A, static_cast<u16>(want[2]));
    Process::Write32(r + 0x4C, (want[1] & 0x3FF) | (want[0] & 0x7FF) << 10 | (want[3] & 0x7FF) << 21);
    Call<void>(0x004671D0);
    done = true;
    return Utils::Format("スナペディアを全部登録しました（%u%%）\nモンスター%u 人物%u ジャラ%u ファッション%u", (unsigned)R8(r + 0x49),
                         (unsigned)want[0], (unsigned)want[1], (unsigned)want[2], (unsigned)want[3]);
}

void Snapedia(MenuEntry *e) {
    if (!RunOnce(e)) return;
    bool done;
    const std::string s = RegisterSnapedia(done);
    Say(s);
}

// ---- 見た目チェンジ ----
// 輪郭・目・髪・声のうち、アイテムを入手するまで一覧に出ない物を、ゲームのイベントと同じく入手済みにする。
// 種類 0〜10 = 輪郭 男/女、目 男/女、髪 男/女、帽子、服、アクセサリー、声 男/女。6〜8 は着る物（持ち物の装備）なので触らない
// 出す文を返す。done = 全部開放できた
std::string OpenLooks(bool &done) {
    done = false;
    const u32 t = Obj(LooksGlobal), im = Obj(ItemGlobal);
    if (!Page() || !t || !im || !Obj(FlagGlobal)) return kNoSave;
    u32 all = 0, made = 0;
    for (u32 pass = 0; pass < 2; ++pass)           // 1回目は表が想定どおりか見るだけ
        for (u32 k = 0; k <= 10; ++k) {
            if (k >= 6 && k <= 8) continue;
            const u32 rec = t + 0x28 + k * 0x1C, p = R32(rec + 8), n = R16(rec + 0x16);
            if (n == 0 || n > 256 || !HeapPtr(p)) return "見た目の表が想定と違うので、何も変えていません";
            for (u32 i = 0; i < n; ++i) {
                const u32 id = R32(p + i * 0x10 + 0xC);
                if (id == 0) continue;             // 初めから使える
                const u32 it = Call<u32>(0x006D96D0, im, id);
                if (!HeapPtr(it)) continue;        // アイテムの記録が無い（DLC の物など）
                const u32 no = R16(it + 0xE);
                if (no == 0 || no >= 0x500) return "見た目の表が想定と違うので、何も変えていません";
                if (pass == 0) { ++all; continue; }
                if (Call<u32>(0x003F13B8, no)) continue;
                Call<void>(0x003F15D8, no, 3, 1);  // 入手済みの記録（セーブに入る）
                ++made;
            }
        }
    if (all == 0) return "見た目の表が想定と違うので、何も変えていません";
    done = true;
    if (made == 0) return "見た目は、もう全部開放されています";
    return Utils::Format("髪型・目・輪郭・声を %u 個開放しました（全%u個）\nゲームの中でセーブすると残ります", (unsigned)made, (unsigned)all);
}

void LooksAll(MenuEntry *e) {
    if (!RunOnce(e)) return;
    bool done;
    const std::string s = OpenLooks(done);
    Say(s);
}

// ---- 称号 ----
// 出す文を返す。done = 全部解放できた
std::string OpenTitles(bool &done) {
    done = false;
    const u32 tr = Obj(TitleGlobal);
    if (!Page() || !tr || !Obj(FlagGlobal) || !Obj(FlagNames)) return kNoSave;
    const u32 n = R16(tr + 0x1A), t = R32(tr + 0xC);
    if (n == 0 || n > 128 || !HeapPtr(t)) return "称号の表が想定と違うので、何も変えていません";
    const u32 mask = Call<u32>(0x003F0B84);        // 一覧に出る称号だけ（ゲームの一覧と同じ条件）
    u32 made = 0, have = 0, all = 0;
    for (u32 i = 0; i < n; ++i) {
        const u32 rec = t + i * 0x14, id = R32(rec);
        if (id == 0 || (R8(rec + 0xA) & ~mask) || R8(rec + 8) >= 128) continue;
        ++all;
        if (!Call<u32>(0x003F1C84, id)) {
            Call<void>(0x003F1E80, id, 3, 1, 0);
            Call<void>(0x003F21C8, id, 3, 0);      // NEW を消す
            ++made;
        }
        have += Call<u32>(0x003F1C84, id) != 0;
    }
    done = have == all;
    return Utils::Format("称号を %u 個解放しました（%u / %u）", (unsigned)made, (unsigned)have, (unsigned)all);
}

void TitlesMenu(MenuEntry *) {
    bool done;
    const std::string s = OpenTitles(done);
    Say(s);
}

} // namespace

// ---- ストーリースキップの画面（StoryMenu.cpp）から ----
bool PlayerReady() { return Page() && Obj(HumanGlobal) && Obj(TitleGlobal) && Obj(FlagNames) && HeapFree(); }

std::string SetPlayerExtras(const PlayerExtras &x) {
    std::string bad;
    const auto need = [&bad](bool ok, const char *name) { if (!ok) bad += std::string(bad.empty() ? "" : "・") + name; };
    if (x.level >= 0) need(SetLevel(x.level), "プレイヤーLv");
    if (x.tRank >= 0) need(SetTRank(x.tRank), "Tランク");
    if (x.humanity >= 0) need(SetHumanity(x.humanity) == 7, "人間性");
    const u32 r = Page();
    const auto count = [r](u32 off, int v) { if (r && v >= 0) Process::Write16(r + off, static_cast<u16>(v)); };
    count(kPassed, x.passed);
    count(kCleared, x.cleared);
    count(kLiked, x.liked);
    bool done = true;
    if (x.titles) OpenTitles(done);
    need(done, "称号");
    done = true;
    if (x.snapedia) RegisterSnapedia(done);
    need(done, "スナペディア");
    done = true;
    if (x.looks) OpenLooks(done);
    need(done, "見た目チェンジ");
    return bad;
}

MenuFolder *CreatePlayerFolder() {
    auto gear = [](const std::string &name, void (*menu)(MenuEntry *), const std::string &value = "", const std::string &note = "") {
        MenuEntry *e = new MenuEntry(name, nullptr, menu, note);
        if (!value.empty()) SetEntrySuffix(e, Cyan(value));
        return e;
    };
    MenuFolder *player = new MenuFolder("プレイヤー");
    *player += gear("名前変更", PlayerNameMenu);
    *player += gear("プレイヤーLv変更", LevelMenu, "200");
    *player += gear("Tランク変更", TRankMenu, "999", "0〜999の入力した数字に変更");

    MenuFolder *book = new MenuFolder("なかよしブック関連");
    *book += gear("ひとことコメント変更", CommentMenu);
    *book += gear("遊んだ時間変更", PlayTimeMenu);
    *book += MakeCount("すれ違った回数変更", "すれ違った回数", kPassed);
    *book += MakeCount("クエストクリア数変更", "クエストクリア数", kCleared);
    *book += MakeCount("「いいよね」された回数変更", "「いいよね」された回数", kLiked);
    *book += new MenuEntry("スナペディア収集率100パーセント", Snapedia);
    *player += book;

    MenuFolder *my = new MenuFolder("マイメニュー関連");
    *my += gear("全人間性レベル変更", HumanityMenu, "5");
    *my += gear("称号全部解放", TitlesMenu);
    *player += my;

    MenuFolder *other = new MenuFolder("その他");
    *other += new MenuEntry("見た目チェンジ全開放", LooksAll,
                            "髪型・目・輪郭・声を全部選べるようにする。\n一度だけ実行。セーブデータに残る");
    *player += other;
    *player += gear("ストーリースキップ", StorySkipMenu, "",
                    "町で使う。話と町の人の依頼を全部終わらせる。\n"
                    "レベルなどの最大化と、アイテム・ジャラなどの\n"
                    "全部入手も一緒にできる（画面で選ぶ）。\n"
                    "実行するとセーブ画面が開く。元に戻せない");
    *player += new MenuEntry("全ミッションクリア", AllMissionsClear, "一度だけ実行。セーブデータに残るので注意");
    return player;
}
} // namespace SW
