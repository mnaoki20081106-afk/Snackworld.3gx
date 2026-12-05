// C++ / EditorCommon.cpp / CTRPF 3gx / Snack World
#include "EditorCommon.hpp"
#include "HeapRoom.hpp"
#include "JaraSearch.hpp"
#include "SnackEditor.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
#include <cstdlib>
#include <malloc.h>
#include <unistd.h>

extern "C" char *fake_heap_end;

using namespace CTRPluginFramework;

namespace sw {

const char *const kDataDir = "/luma/plugins/00040000001C1800/jara/";

EditorAssets &Assets()
{
    static EditorAssets a;
    return a;
}

size_t FreeHeapBytes()
{
    const struct mallinfo mi = mallinfo();
    const char *top = static_cast<const char *>(sbrk(0));
    const size_t tail = (top != (const char *)-1 && fake_heap_end > top) ? (size_t)(fake_heap_end - top) : 0;
    return tail + (size_t)mi.fordblks;
}

bool HeapRoom(size_t bytes)
{
    constexpr size_t kReserve = 64u * 1024;     // left for CTRPF, the keyboard and small allocations afterwards
    // fast path: the untouched top of the heap is one block, so enough there means yes (no allocation at all)
    const char *top = static_cast<const char *>(sbrk(0));
    if (top != (const char *)-1 && fake_heap_end > top && (size_t)(fake_heap_end - top) >= bytes + kReserve) return true;
    void *p = std::malloc(bytes + kReserve);
    if (!p) return false;
    std::free(p);
    return true;
}

bool EnsureEditorMemory()
{
    // first open: tables (jara editor ~430 KB) + bottom screen buffer (150 KB) + picture cache (~200 KB) + working memory;
    // later opens (assets still loaded): picture cache + working memory
    const size_t need = Assets().tried ? 400u * 1024 : 1300u * 1024;   // v1.0.100 と同じ（表は開いた時に全部読む）
    const size_t freeB = FreeHeapBytes();
    if (freeB >= need) return true;
    MessageBox(Utils::Format("メモリが足りないので開けません\n空き %u KB / 必要 約 %u KB\n"
                             "他の大きい機能を閉じてから試してください", (unsigned)(freeB / 1024), (unsigned)(need / 1024)))();
    return false;
}

void EditorAssets::Load()
{
    if (tried) return;
    tried = true;
    const std::string d = kDataDir;
    t.LoadAll(d);
    jaraIcons.Open(d + "jara_icons.bin");
    parts.Open(d + "ui_parts.bin");
    faces.Open(d + "snack_faces.bin");
    cards.Open(d + "snack_cards.bin");
}

void EditorAssets::Unload()
{
    t = JaraTables();
    jaraIcons.Close(); parts.Close(); faces.Close(); cards.Close();
    tried = false;
}

void ReleaseEditorMemory()
{
    Assets().Unload();
    ReleaseCanvasBuffers();
}

std::string EditorAssets::MissingList() const
{
    std::string m;
    auto add = [&](bool ok, const char *n) { if (!ok) m += std::string(m.empty() ? "" : " ") + n; };
    add(t.jara.Loaded(), "jara.csv"); add(t.waza.Loaded(), "waza.csv"); add(t.jbreak.Loaded(), "break.csv");
    add(t.omake.Loaded(), "omake.csv"); add(t.snack.Loaded(), "snack.csv"); add(t.charaWaza.Loaded(), "chara_waza.csv");
    add(jaraIcons.Loaded(), "jara_icons.bin"); add(parts.Loaded(), "ui_parts.bin");
    add(faces.Loaded(), "snack_faces.bin"); add(cards.Loaded(), "snack_cards.bin");
    return m;
}

const char *ColorName(u32 c)
{
    static const char *k[] = { "なし", "レッド", "ブルー", "イエロー", "グリーン", "パープル", "ピンク", "ブラウン",
                               "ホワイト", "ブラック", "ゴールド", "シルバー" };
    return c <= 11 ? k[c] : "?";
}

const char *RarityName(int i)
{
    static const char *k[] = { "プチレア", "レア", "グレートレア", "スーパーグレートレア", "レジェンドレア" };
    return i >= 0 && i <= 4 ? k[i] : "?";
}

const char *TribeName(int t)
{
    static const char *k[] = { "-", "ビースト", "ファイター", "ネイチャー", "リザード", "ワンダー", "デーモン",
                               "アンデッド", "マシン", "マリン", "スピリット", "ドラゴン", "フレンド" };
    return t >= 0 && t <= 12 ? k[t] : "?";
}

// CHARA_BASE_BATTLE_INFO p16. 0 = プチレア は実機の詳細画面で確認（ゴーレム）。1 / 2 の表示名はまだ確認していないので値のまま出す。
const char *SnackRareName(int r)
{
    static const char *k[] = { "プチレア", "レア値1 (名前未確認)", "レア値2 (名前未確認)" };
    return r >= 0 && r <= 2 ? k[r] : "?";
}

void DrawTopRows(Canvas &top, const std::vector<std::pair<std::string, std::string>> &rows)
{
    int y = 12;
    for (const auto &r : rows) {
        top.Text(10, y, r.first, pal::Label);
        top.Text(110, y, FitText(r.second, 284), { 220, 220, 222 });
        y += 20;
        if (y > 220) break;
    }
}

std::string SkillName(u32 id, const Table &a, const Table &b)
{
    if (id == 0) return "(なし)";
    const TableEntry *e = a.Find(id);
    if (!e) e = b.Find(id);
    if (!e) return "未登録 " + Hex8(id);
    std::string s = e->name;
    if (e->Unused()) s += " [没]";
    return s;
}

void DrawTechIcon(Canvas &c, int x, int y, u32 id, bool isBreak)
{
    EditorAssets &A = Assets();
    const TableEntry *e = isBreak ? A.t.jbreak.Find(id) : A.t.waza.Find(id);
    if (!e) e = isBreak ? A.t.waza.Find(id) : A.t.jbreak.Find(id);
    const int icon = ExtraInt(e, col::WIcon, -1);
    if (!e || icon < 0) return;
    c.Blit(A.parts.Get(isBreak ? "ped1" : "ped2"), x, y);
    c.Blit(A.parts.Get("w" + std::to_string(icon)), x, y);
}

std::string FoldYomi(const std::string &s)
{
    std::string f = FoldForSearch(s);
    const std::string vu = "\xE3\x82\x94", u = "\xE3\x81\x86";   // ゔ -> う
    for (size_t p; (p = f.find(vu)) != std::string::npos;) f.replace(p, vu.size(), u);
    return f;
}

namespace {
std::string Mark(const TableEntry *e)
{
    std::string m;
    if (e && e->Unused()) m += " [没]";
    if (e && e->flags.find("DLC") != std::string::npos) m += " [DLC]";
    return m;
}
std::string Haystack(const TableEntry &e)
{
    std::string h = Hex8(e.id) + " " + e.category + " " + e.flags;
    for (const Str &x : e.extra) h += " " + x;
    return h;
}
}

bool PickSkill(const std::string &title, std::vector<std::pair<std::string, const Table *>> sources, u32 current, u32 &out)
{
    if (FreeHeapBytes() < 160u * 1024) {
        MessageBox(Utils::Format("メモリが足りないので一覧を開けません (空き %u KB)", (unsigned)(FreeHeapBytes() / 1024)))();
        return false;
    }
    // index only: no per-entry strings (waza.csv alone is ~1100 rows; the heap is small)
    struct Ref { const TableEntry *e; u16 cat; };
    std::vector<Ref> all;
    std::vector<std::string> cats;
    size_t total = 0;
    for (auto &src : sources) if (src.second->Loaded()) total += src.second->All().size();
    all.reserve(total);
    for (auto &src : sources) {
        if (!src.second->Loaded()) continue;
        for (const TableEntry &e : src.second->All()) {
            const std::string c = src.first + " / " + (e.category.empty() ? Str("(未分類)") : e.category);
            auto it = std::find(cats.begin(), cats.end(), c);
            if (it == cats.end()) { cats.push_back(c); it = cats.end() - 1; }
            all.push_back({ &e, (u16)(it - cats.begin()) });
        }
    }
    const std::string head = title + "\n現在: " + Hex8(current);
    bool charaFirst = true;   // 開いたらまずキャラ選択画面。B でカテゴリの一覧（すべて・ID入力など）へ
    for (;;) {
        std::vector<PickItem> cItems;
        cItems.push_back({ "すべて (" + std::to_string(all.size()) + "件)", "" });
        for (const std::string &c : cats) cItems.push_back({ c, "" });
        cItems.push_back({ "ID入力 (16進)", "" });
        cItems.push_back({ "(なし) = 00000000", "" });
        const int ci = charaFirst ? (int)byCharaIdx + 1 : PickWithSearch(head + "\nカテゴリ", cItems);
        charaFirst = false;
        if (ci < 0) return false;
        if (ci == (int)cItems.size() - 2) {
            Keyboard kh(title + "\nIDを16進で入力 (一覧に無いIDはゲームが落ちることがある)");
            kh.IsHexadecimal(true);
            u32 v = current;
            if (kh.Open(v, current) < 0) continue;
            out = v;
            return true;
        }
        if (ci == (int)cItems.size() - 1) { out = 0; return true; }
        std::vector<u16> pick;                       // indices into all
        for (size_t i = 0; i < all.size(); ++i)
            if (ci == 0 || all[i].cat == (u16)(ci - 1)) pick.push_back((u16)i);
        const std::string catTitle = cItems[ci].label;
        std::vector<PickItem>().swap(cItems);
        auto label = [&](size_t k) {
            const Ref &r = all[pick[k]];
            return std::string(r.e->id == current ? "> " : "  ") + r.e->name + Mark(r.e) + "  " + Hex8(r.e->id)
                   + (ci == 0 ? "  <" + cats[r.cat] + ">" : "");
        };
        auto hay = [&](size_t k) { const Ref &r = all[pick[k]]; return Haystack(*r.e) + " " + cats[r.cat]; };
        const int ei = PickWithSearch(head + "\n" + catTitle, pick.size(), label, hay);
        if (ei < 0) continue;
        out = all[pick[ei]].e->id;
        return true;
    }
}

// ジャラワザ用の一覧: 武器ごとのカテゴリに「わざ（白）」「ジャラブレイク（黄）」「魔王ワザ（紫）」をまとめる。
// 魔王ワザの武器は名前から（魔斬スラッシュ=ソード / 魔撃ブレイク=アックス / 魔刃ストライク=ナイフ /
// 魔閃ジャベリン=スピア / 魔弓ショット=ボウ / 魔弾ジェノサイド=スタッフ）。
// 敵・ボス・没のワザは「キャラから選ぶ」（chara_waza.csv: そのキャラが使うワザ）と、どのキャラも使わないものだけの一覧
bool PickWaza(const std::string &title, const Table &waza, const Table &brk, u32 current, u32 &out)
{
    if (FreeHeapBytes() < 160u * 1024) {
        MessageBox(Utils::Format("メモリが足りないので一覧を開けません (空き %u KB)", (unsigned)(FreeHeapBytes() / 1024)))();
        return false;
    }
    enum : u8 { kNormal, kBreak, kMaou };
    struct Ref { const TableEntry *e; u16 cat; u8 kind; };
    static const char *const kWeapons[] = { "ソード", "アックス", "ナイフ", "スピア", "ボウ", "スタッフ", "シールド" };
    static const struct { u32 id; const char *weapon; } kMaouWeapon[] = {
        { 0xF3145700, "ソード" }, { 0xE1A1F8EE, "アックス" }, { 0x591D9F8B, "ナイフ" },
        { 0xC4CAA732, "スピア" }, { 0x7C76C057, "ボウ" },     { 0x6EC36FB9, "スタッフ" },
    };
    const std::string kOther = "その他(敵・ボス・没)";
    const std::string kByChara = "キャラから選ぶ (人物・モンスター・ボス)";
    const std::string kNoChara = "キャラが使わないワザ (没など)";
    const Table &cw = Assets().t.charaWaza;
    std::vector<u32> usedByChara;                            // 何かのキャラが使うワザ
    if (cw.Loaded()) {
        for (const TableEntry &c : cw.All())
            for (const Str &x : c.extra) usedByChara.push_back((u32)std::strtoul(x.c_str(), nullptr, 16));
        std::sort(usedByChara.begin(), usedByChara.end());
    }
    auto charaUses = [&](u32 id) { return std::binary_search(usedByChara.begin(), usedByChara.end(), id); };
    std::vector<std::string> cats(std::begin(kWeapons), std::end(kWeapons));
    auto catIndex = [&](const std::string &name) {
        auto it = std::find(cats.begin(), cats.end(), name);
        if (it == cats.end()) { cats.push_back(name); it = cats.end() - 1; }
        return (u16)(it - cats.begin());
    };
    auto after = [](const std::string &s, const std::string &prefix) {
        return s.compare(0, prefix.size(), prefix) == 0 ? s.substr(prefix.size()) : std::string();
    };
    std::vector<Ref> all;
    std::vector<Ref> other;                                  // その他 は最後に並べる
    all.reserve((waza.Loaded() ? waza.All().size() : 0) + (brk.Loaded() ? brk.All().size() : 0));
    const u16 otherIdx = 0xFFFF;
    auto add = [&](const TableEntry &e, u8 kind) {
        const std::string cat(e.category.c_str());
        std::string w;
        if (kind == kNormal) {
            if (cat == "魔王ワザ") {
                for (const auto &m : kMaouWeapon) if (m.id == e.id) w = m.weapon;
                if (!w.empty()) { all.push_back({ &e, catIndex(w), kMaou }); return; }
                all.push_back({ &e, catIndex(cat), kMaou });
                return;
            }
            w = after(cat, "わざ:");
        } else {
            w = after(cat, "ブレイク:");
        }
        if (cat.compare(0, kOther.size(), kOther) == 0) { other.push_back({ &e, otherIdx, kind }); return; }
        all.push_back({ &e, catIndex(w.empty() ? cat : w), kind });
    };
    if (waza.Loaded()) for (const TableEntry &e : waza.All()) add(e, kNormal);
    if (brk.Loaded()) for (const TableEntry &e : brk.All()) add(e, kBreak);
    const u16 byCharaIdx = catIndex(kByChara);   // 表が読めていなくても必ず出す（選んだ時に読み直す）
    if (!other.empty()) {
        // chara_waza.csv があれば、キャラが使うものは「キャラから選ぶ」へ（ここには並べない。すべて・検索には出る）
        const u16 oi = catIndex(cw.Loaded() ? kNoChara : kOther);
        const u16 hidden = cw.Loaded() ? byCharaIdx : oi;
        for (Ref r : other) { r.cat = (cw.Loaded() && charaUses(r.e->id)) ? hidden : oi; all.push_back(r); }
        std::vector<Ref>().swap(other);
    }
    // カテゴリの中は わざ → ブレイク → 魔王ワザ の順
    std::stable_sort(all.begin(), all.end(), [](const Ref &a, const Ref &b) {
        return a.cat != b.cat ? a.cat < b.cat : a.kind < b.kind;
    });
    const std::string yellow = Color(255, 215, 0), purple = Color(200, 120, 255);
    const std::string white = Color(255, 255, 255);
    const std::string head = title + "\n現在: " + Hex8(current) + "\n" + yellow + "黄=ジャラブレイク " + purple + "紫=魔王ワザ" + white;
    bool charaFirst = true;   // 開いたらまずキャラ選択画面。B でカテゴリの一覧（すべて・ID入力など）へ
    for (;;) {
        std::vector<PickItem> cItems;
        cItems.push_back({ "すべて (" + std::to_string(all.size()) + "件)", "" });
        for (const std::string &c : cats) cItems.push_back({ c, "" });
        cItems.push_back({ "ID入力 (16進)", "" });
        cItems.push_back({ "(なし) = 00000000", "" });
        const int ci = charaFirst ? (int)byCharaIdx + 1 : PickWithSearch(head + "\nカテゴリ", cItems);
        charaFirst = false;
        if (ci < 0) return false;
        if (ci == (int)cItems.size() - 2) {
            Keyboard kh(title + "\nIDを16進で入力 (一覧に無いIDはゲームが落ちることがある)");
            kh.IsHexadecimal(true);
            u32 v = current;
            if (kh.Open(v, current) < 0) continue;
            out = v;
            return true;
        }
        if (ci == (int)cItems.size() - 1) { out = 0; return true; }
        if (ci - 1 == (int)byCharaIdx) {
            // キャラを顔の一覧から選ぶ → そのキャラが使うワザ。B でキャラ選びに戻る
            static u32 lastChara = 0;
            // 表が無ければここで読み直す。それでも無ければ理由を出す（区分の一覧に黙って戻らない）
            JaraTables &tt = Assets().t;
            if (!tt.charaWaza.Loaded()) tt.charaWaza.Load(std::string(kDataDir) + "chara_waza.csv");
            if (!tt.snack.Loaded()) tt.snack.Load(std::string(kDataDir) + "snack.csv");
            if (!tt.charaWaza.Loaded() || !tt.snack.Loaded()) {
                MessageBox(Utils::Format("キャラの表が読めません:%s%s\n%s に置いてください（3gxを更新で入ります）\n空き %u KB",
                                         tt.charaWaza.Loaded() ? "" : " chara_waza.csv", tt.snack.Loaded() ? "" : " snack.csv",
                                         kDataDir, (unsigned)(FreeHeapBytes() / 1024)))();
                continue;
            }
            for (;;) {
                u32 who = lastChara;
                if (!PickCharaGrid(title + "：ワザを使うキャラを選ぶ", who)) break;
                lastChara = who;
                const TableEntry *ce = cw.Find(who);
                if (!ce) continue;
                std::vector<const TableEntry *> list;
                for (const Str &x : ce->extra) {
                    const u32 id = (u32)std::strtoul(x.c_str(), nullptr, 16);
                    const TableEntry *e = waza.Find(id);
                    if (!e && brk.Loaded()) e = brk.Find(id);
                    if (e) list.push_back(e);
                }
                if (list.empty()) continue;
                const std::string ttl = head + "\n" + ce->name.c_str() + " のワザ";
                auto lab = [&](size_t k) {
                    return std::string(list[k]->id == current ? "> " : "  ") + list[k]->name + Mark(list[k]) + "  " + Hex8(list[k]->id);
                };
                auto hy = [&](size_t k) { return Haystack(*list[k]); };
                const int wi = PickWithSearch(ttl, list.size(), lab, hy);
                if (wi < 0) continue;
                out = list[wi]->id;
                return true;
            }
            continue;
        }
        std::vector<u16> pick;
        for (size_t i = 0; i < all.size(); ++i)
            if (ci == 0 || all[i].cat == (u16)(ci - 1)) pick.push_back((u16)i);
        const std::string catTitle = cItems[ci].label;
        std::vector<PickItem>().swap(cItems);
        auto label = [&](size_t k) {
            const Ref &r = all[pick[k]];
            const std::string col = r.kind == kBreak ? yellow : r.kind == kMaou ? purple : std::string();
            return col + (r.e->id == current ? "> " : "  ") + r.e->name + Mark(r.e) + "  " + Hex8(r.e->id)
                   + (ci == 0 ? "  <" + cats[r.cat] + ">" : "");
        };
        auto hay = [&](size_t k) {
            const Ref &r = all[pick[k]];
            return Haystack(*r.e) + " " + cats[r.cat] + (r.kind == kBreak ? " ブレイク" : r.kind == kMaou ? " 魔王" : "");
        };
        const int ei = PickWithSearch(head + "\n" + catTitle, pick.size(), label, hay);
        if (ei < 0) continue;
        out = all[pick[ei]].e->id;
        return true;
    }
}

} // namespace sw
