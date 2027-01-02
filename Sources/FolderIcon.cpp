// メニューのフォルダのアイコン。形は FolderShapes.hpp
#include "FolderIcon.hpp"
#include "FolderShapes.hpp"
#include <algorithm>

extern "C" unsigned char *CheckedCheckbox, *UnCheckedCheckbox, *Settings15;   // チェックボックスと歯車
extern "C" unsigned char *FolderFilled; // CTRPF 0.7.4 Icons/FolderFilled.c（Icon::DrawFolder が描く画像）

namespace SW {
using CTRPluginFramework::Color;

const Color kFolderDefault(0x4778FFFF);

static int sShape = 0;
int FolderShapeCount() { return sizeof kFolderShapes / sizeof *kFolderShapes; }
const char *FolderShapeName(int i) { return kFolderShapes[i].name; }
int FolderShapeDot(int i, int x, int y) {
    const char c = kFolderShapes[i].dots[y * 15 + x];
    return (c <= '9' ? c - '0' : c - 'a' + 10) * 17;
}
int FolderShapeNow() { return sShape; }
void SetFolderShape(int i) { sShape = i >= 0 && i < FolderShapeCount() ? i : 0; }

void SetFolderColor(const Color &color) {
    static unsigned char icon[900];     // A, B, G, R。列ごとに下から上
    unsigned char *p = icon;
    for (int x = 0; x < 15; x++)
        for (int y = 14; y >= 0; y--) {
            *p++ = FolderShapeDot(sShape, x, y);
            *p++ = color.b;
            *p++ = color.g;
            *p++ = color.r;
        }
    FolderFilled = icon;
}

void SetIconGaming(const Color *color) {
    static unsigned char *const old[3] = {CheckedCheckbox, UnCheckedCheckbox, Settings15};
    static unsigned char icon[3][900];
    unsigned char **const now[3] = {&CheckedCheckbox, &UnCheckedCheckbox, &Settings15};
    for (int k = 0; k < 3; k++) {
        if (!color) { *now[k] = old[k]; continue; }
        for (int i = 0; i < 900; i += 4) {
            const unsigned char *from = old[k] + i;
            unsigned char *to = icon[k] + i;
            // 元のチェックは濃い緑（赤が 27 くらい）、箱は薄い緑（200 くらい）。赤が少ないほどチェック = 黒くする
            const int box = k == 0 && from[0] == 255 ? std::clamp((from[3] - 27) * 255 / 173, 0, 255) : 255;
            to[0] = from[0];
            to[1] = color->b * box / 255;
            to[2] = color->g * box / 255;
            to[3] = color->r * box / 255;
        }
        *now[k] = icon[k];
    }
}
} // namespace SW
