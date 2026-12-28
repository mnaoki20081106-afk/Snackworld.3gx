// C++ / GridPicker.hpp / CTRPF 3gx / Snack World — paged icon grid (jara change / owned jara / snack change)
#pragma once

#include "Ui.hpp"
#include <3ds/types.h>
#include <functional>
#include <string>
#include <vector>

namespace sw {

struct GridCell {
    u32 id = 0;                 // master id / param id
    int ref = -1;               // caller's index (owned slot list etc.)
    std::string search;         // text matched by 検索 (name, yomi, category ...)
    bool tail = false;          // 図鑑外 / 非正規: always after the others, whatever the sort
};

struct GridSpec {
    Rgb header = pal::HeadOrange;
    Rgb cursor = pal::Focus;
    std::string title;          // header text
    std::string unit;           // "種" / "本" / "体"
    bool subBar = false;        // "変更前 → 変更後" bar
    std::string fromName;
    int cols = 6, rows = 3;
    int ox = 22, oy = 48, pitchX = 46, pitchY = 46, cellW = 45, cellH = 45;
    Rect leftArrow{ 6, 98, 13, 39 }, rightArrow{ 300, 98, 14, 39 };
    Rect scroll{ 22, 187, 275, 7 };
    std::vector<std::string> tabs;  // L/R filter labels; empty = no tab row
    std::string note;               // grey note left of the sort pill (owned list)
    std::vector<std::string> sorts; // "番号順" ...
    std::string third = "ID入力";   // third bottom button: "ID入力" (SELECT) or "B閉じる"
};

struct GridHooks {
    std::function<void(Canvas &, const GridCell &, int x, int y)> drawCell;     // x/y = cell top-left
    std::function<bool(const GridCell &, const GridCell &, int sort)> less;     // ordering inside one group
    std::function<bool(const GridCell &, int tab)> inTab;
    std::function<std::string(const GridCell &)> name;                          // sub bar "→ name"
    std::function<void(Canvas &top, const GridCell *focused, int sort)> drawTop;
    // 選んでも閉じずに続ける画面用（出現モンスター変更）。どちらも無ければ今まで通り
    std::function<void(const GridCell &)> onPick;                               // 選んだ時。閉じない
    std::function<bool(const Input &, bool topRow)> keys;                       // 先にボタンを受け取る。true = 使った
    std::function<bool()> away;                                                 // true = カーソルは上画面にある
};

struct GridState {
    int sort = 0;
    int tab = 0;
    std::string query;
};

struct GridResult {
    enum Kind { Cancel, Picked, IdInput } kind = Cancel;
    int index = -1;             // into the cells vector given to RunGrid
    u32 id = 0;
};

// currentId: entry the cursor starts on (and which gets the green mark), 0 = none.
GridResult RunGrid(const GridSpec &spec, const GridHooks &hooks, const std::vector<GridCell> &cells,
                   GridState &state, u32 currentId);

} // namespace sw
