#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
void SetEntityColor(bool on, u8 r, u8 g, u8 b);     // EntityColor.cpp。毎フレーム呼んでよい
void SetTerrainColor(bool on, u8 r, u8 g, u8 b);    // 地面・建物・置物
CTRPluginFramework::MenuFolder *MakeEntityColorFolder();    // EntityColorMenu.cpp
CTRPluginFramework::MenuFolder *MakeTerrainColorFolder();
void EntityColorTick();                             // メニューの毎フレーム（1 色だけ ON にする）
}
