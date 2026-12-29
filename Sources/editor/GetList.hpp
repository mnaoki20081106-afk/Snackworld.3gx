// C++ / GetList.hpp / CTRPF 3gx / Snack World — 「これらを入手します」の一覧と確認（全ジャラ / 全スナック / 全装備入手）
#pragma once

#include <3ds/types.h>
#include <string>
#include <vector>

namespace sw {

struct GetItem {
    u32 id = 0;
    int rare = 0;                 // 0 プチレア .. 4 レジェンドレア
    std::string name;
};

struct GetRoom {                  // 入れ物ごとの空き（防具は部位ごと）
    std::string part;
    u32 need = 0, free = 0;
};

void SortByRare(std::vector<GetItem> &items);   // レア度の高い順。同じなら元の順
// pack = アイコンのファイル、size = その 1 辺（ジャラ・防具 44、スナック 32）。Y で名前の一覧に切り替え
// 一覧を出して「はい」なら true。空きが足りない時は、その後でもう一度警告する
bool ConfirmGet(const std::string &title, const std::string &what, const std::vector<GetItem> &items,
                const std::vector<GetRoom> &rooms, const char *pack, int size);

} // namespace sw
