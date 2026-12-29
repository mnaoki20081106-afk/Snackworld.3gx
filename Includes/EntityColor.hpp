#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
void SetEntityColor(bool on, u8 r, u8 g, u8 b);     // EntityColor.cpp。毎フレーム呼んでよい
CTRPluginFramework::MenuFolder *MakeEntityColorFolder();    // EntityColorMenu.cpp
void EntityColorTick();                             // メニューの毎フレーム（1 色だけ ON にする）
}
