// C++ / EditorCommon.hpp / CTRPF 3gx / Snack World — tables, sprite packs and shared helpers of both editors
#pragma once

#include "JaraTables.hpp"
#include "SpritePack.hpp"
#include "Ui.hpp"
#include <string>
#include <utility>
#include <vector>

namespace sw {

extern const char *const kDataDir;        // /luma/plugins/00040000001C1800/jara/

struct EditorAssets {
    JaraTables t;
    SpritePack jaraIcons{ 32 };           // jara_icons.bin  44x44 per jara id
    SpritePack parts{ 48 };               // ui_parts.bin    tags, hearts, orbs, beans, technic icons
    SpritePack faces{ 32 };               // snack_faces.bin 32x32 per param id
    SpritePack cards{ 2 };                // snack_cards.bin 92x64 per param id
    Table fashion;                        // fashion.csv（ファッションの画面だけが読む）
    SpritePack fashionIcons{ 32 };        // fashion_icons.bin 44x44 per item id
    bool tried = false;
    void Load();                          // once; missing files only disable their pictures
    void LoadFashion();                   // ファッションの画面用: fashion.csv と絵だけ
    void Unload();                        // frees tables and picture caches (Load reads them again)
    std::string MissingList() const;
};
EditorAssets &Assets();

// Free bytes left in the plugin heap (top of heap + free chunks). The editor needs (jara editor, the larger one):
// tables read on first use ~0.43 MB (jara / waza / break / omake), one 320x240 screen buffer 0.15 MB (the top screen
// has none: it is only text), picture cache up to ~0.2 MB (RGB565 + alpha), and working memory.
size_t FreeHeapBytes();
// false = not enough memory: shows a message with the numbers instead of letting an allocation abort the plugin
bool EnsureEditorMemory(size_t firstNeed = 1300u * 1024);
// エディターの画面を開いている間、ゲームを止める。表や絵を読む前に作ると、「読み込み中…」も出す（もう読んであれば出さない）
struct EditorOpen {
    EditorOpen();
    ~EditorOpen();
    EditorOpen(const EditorOpen &) = delete;
    EditorOpen &operator=(const EditorOpen &) = delete;
};
// After an editor closes (game playing again): give tables, pictures and screen buffers back to the heap,
// so the rest of the plugin (updater, keyboard, CTRPF tools) has the memory again.
void ReleaseEditorMemory();

const char *ColorName(u32 colorId);       // 1 レッド .. 11 シルバー
const char *RarityName(int idx);          // 0 プチレア .. 4 レジェンドレア
const char *TribeName(int tribe);         // 1 ビースト .. 12 フレンド
const char *SnackRareName(int rare);      // CHARA_BASE p16: 0 プチレア (実機確認), 1 / 2 は名前未確認

// Top screen: label column at x 10, value column at x 110, 20 px per row (mock).
void DrawTopRows(Canvas &top, const std::vector<std::pair<std::string, std::string>> &rows);

// waza / break / omake list picker (category list + search, CTRPF keyboard UI)
bool PickSkill(const std::string &title, std::vector<std::pair<std::string, const Table *>> sources, u32 current, u32 &out);
// ジャラワザ用: 武器カテゴリに わざ（白）/ ジャラブレイク（黄）/ 魔王ワザ（紫）をまとめた一覧
bool PickWaza(const std::string &title, const Table &waza, const Table &brk, u32 current, u32 &out);

// technic icon on its base (20x20): pedestal 2 (blue rim) for waza, 1 (plain) for jara break, as in the mock
void DrawTechIcon(Canvas &c, int x, int y, u32 techId, bool isBreak);
std::string SkillName(u32 id, const Table &first, const Table &second);

std::string FoldYomi(const std::string &s);   // FoldForSearch + ゔ -> う (名前順)

} // namespace sw
