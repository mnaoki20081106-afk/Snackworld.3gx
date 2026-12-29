#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
// 主人公のモデルを、選んだスナックのモデルに置き換える。次にキャラが作られる時（マップの移動・出撃）に変わる
CTRPluginFramework::MenuEntry *MakePlayerModelEntry();
}
