// 生成: tools/folder_icon.py（元画像 assets/folder_icon.svg）。手で編集しない
#include "FolderIcon.hpp"

extern "C" unsigned char *FolderFilled; // CTRPF 0.7.4 Icons/FolderFilled.c（Icon::DrawFolder が描く画像）

namespace SW {
using CTRPluginFramework::Color;

const Color kFolderDefault(0x4778FFFF);

void SetFolderColor(const Color &color) {
    // 上の行から。ビット 0 = 左端
    static const u16 rows[15] = {0x0000, 0x001F, 0x7FFF, 0x7FFF, 0x0000, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x0000};
    static unsigned char icon[900];     // A, B, G, R。列ごとに下から上
    unsigned char *p = icon;
    for (int x = 0; x < 15; x++)
        for (int y = 14; y >= 0; y--) {
            *p++ = rows[y] >> x & 1 ? 255 : 0;
            *p++ = color.b;
            *p++ = color.g;
            *p++ = color.r;
        }
    FolderFilled = icon;
}
} // namespace SW
