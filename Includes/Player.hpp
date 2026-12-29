#pragma once
#include <CTRPluginFramework.hpp>
#include <string>

namespace SW {
CTRPluginFramework::MenuFolder *CreatePlayerFolder();   // プレイヤー（Player.cpp）

struct PlayerExtras {           // -1 = 変えない
    int level = -1, tRank = -1, humanity = -1, passed = -1, cleared = -1, liked = -1;
    bool titles = false, snapedia = false, looks = false;
};
bool PlayerReady();                                     // 今、上の物を変えられる
std::string SetPlayerExtras(const PlayerExtras &x);     // できなかった物の名前。全部できたら空
}
