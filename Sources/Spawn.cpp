// C++20 / Spawn.cpp / CTRPF 3gx / Snack World (00040000001C1800) Update build — 出現モンスター変更
#include "Cheats.hpp"
#include "Game.hpp"
#include "Patch.hpp"
#include "editor/Editor.hpp"
#include "editor/SnackEditor.hpp"
#include <algorithm>
#include <vector>

using namespace CTRPluginFramework;

extern "C" void sw_spawn_pick();
extern "C" volatile u32 sw_spawn_count;
extern "C" volatile u32 sw_spawn_ids[];

namespace SW {
namespace {
constexpr u32 kSpawnMax = 40;          // SpawnPick.s の sw_spawn_ids と同じ
constexpr u32 kSpawnRelay = 0x00792FE8;
CodePatch sSpawnRelay(kSpawnRelay, {0xE51FF004, reinterpret_cast<u32>(&sw_spawn_pick)});   // OFF でも残す
CodePatch sSpawnHook(0x004BE390, {MakeBL(0x004BE390, kSpawnRelay)});

u32 Word(u32 a) {
    u32 v = 0;
    return a != 0 && Process::Read32(a, v) ? v : 0;
}

// 今いるダンジョンの出現表（クエストの表、無ければダンジョンの表）に載っている敵。ダンジョンの外なら空
//   管理：+0xC 表の先頭、+0x1A 表の数。表 0xC バイト：+4 件数、+6 容量、+8 中身。中身 0xC バイト：+0 敵の ID、+4 重み、+8 条件
} // namespace

std::vector<u32> CurrentSpawns() {
    std::vector<u32> out;
    const u32 battle = Word(Word(0x00804CA8));
    if (battle == 0)
        return out;
    for (const u32 slot : {0x99A14u, 0x99A10u}) {
        const u32 owner = Word(battle + slot), book = owner ? Word(owner + 0x10) : 0;
        const u32 tables = book ? Word(book + 0xC) : 0, count = book ? Word(book + 0x18) >> 16 : 0;
        if (tables == 0 || count == 0 || count > 0x400)
            continue;
        for (u32 i = 0; i < count; i++) {
            const u32 n = Word(tables + i * 0xC + 4) & 0xFFFF, rows = Word(tables + i * 0xC + 8);
            for (u32 k = 0; rows != 0 && k < n && k < 0x100; k++) {
                const u32 id = Word(rows + k * 0xC);
                if (id != 0 && out.size() < kSpawnMax && std::find(out.begin(), out.end(), id) == out.end())
                    out.push_back(id);
            }
        }
        break;
    }
    return out;
}

void SpawnListMenu(MenuEntry *) {
    if (!IsSupportedBuild())
        return;
    const std::vector<u32> now = CurrentSpawns();
    std::vector<u32> list(sw_spawn_ids, sw_spawn_ids + sw_spawn_count);
    const bool fresh = list.empty();
    if (fresh)
        list = now;
    const bool ok = sw::EditSpawnList(list, kSpawnMax);
    sw::RestoreEditorMenuScreens();
    if (!ok)
        return;
    if (fresh && list == now)          // 何も変えていない = 元のまま
        list.clear();
    sw_spawn_count = 0;
    for (u32 i = 0; i < list.size(); i++)
        sw_spawn_ids[i] = list[i];
    if (list.empty()) {
        if (sSpawnHook.IsApplied())
            sSpawnHook.Restore();
        return;
    }
    sw_spawn_count = list.size();
    if (!sSpawnHook.IsApplied() && (!sSpawnRelay.Apply() || !sSpawnHook.Apply())) {
        sw_spawn_count = 0;
        MessageBox("反映できませんでした（ゲームのコードが想定と違います）")();
    }
}
} // namespace SW
