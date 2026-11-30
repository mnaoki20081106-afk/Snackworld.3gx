// C++ / EditorCommon.cpp / CTRPF 3gx / Snack World
#include "EditorCommon.hpp"
#include "JaraSearch.hpp"
#include <CTRPluginFramework.hpp>
#include <algorithm>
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

bool EnsureEditorMemory()
{
    // first open: tables + screen buffers + picture cache; later opens: picture cache + working memory
    const size_t need = Assets().tried ? 400u * 1024 : 1300u * 1024;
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
    add(t.omake.Loaded(), "omake.csv"); add(t.snack.Loaded(), "snack.csv");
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
    for (;;) {
        std::vector<PickItem> cItems;
        cItems.push_back({ "すべて (" + std::to_string(all.size()) + "件)", "" });
        for (const std::string &c : cats) cItems.push_back({ c, "" });
        cItems.push_back({ "ID入力 (16進)", "" });
        cItems.push_back({ "(なし) = 00000000", "" });
        const int ci = PickWithSearch(head + "\nカテゴリ", cItems);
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

} // namespace sw
