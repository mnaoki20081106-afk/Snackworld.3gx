#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
extern const CTRPluginFramework::Color kFolderDefault;
// メニューのフォルダアイコンを assets/folder_icon.svg の形とこの色にする（CTRPF の FolderFilled を差し替える）
void SetFolderColor(const CTRPluginFramework::Color &color);
}
