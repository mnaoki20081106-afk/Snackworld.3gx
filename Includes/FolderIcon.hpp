#pragma once
#include <CTRPluginFramework.hpp>

namespace SW {
extern const CTRPluginFramework::Color kFolderDefault;
// 形（0 = 元の形）。替えたら SetFolderColor をもう一度呼ぶ
int FolderShapeCount();
const char *FolderShapeName(int i);
int FolderShapeDot(int i, int x, int y);      // 濃さ 0〜255
int FolderShapeNow();
void SetFolderShape(int i);
// メニューのフォルダアイコンを今の形とこの色にする（CTRPF の FolderFilled を差し替える）
void SetFolderColor(const CTRPluginFramework::Color &color);
// ゲーミングの間、チェックボックスと歯車をこの色に（チェックは黒）。nullptr = 元の絵
void SetIconGaming(const CTRPluginFramework::Color *color);
}
