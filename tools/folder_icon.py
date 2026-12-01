#!/usr/bin/env python3
"""assets/folder_icon.png (15x15) -> Sources/FolderIcon.cpp

CTRPF 0.7.4 の Icon::DrawImg の並び: 1 ピクセル 4 バイト (A, B, G, R)、列ごと (x が外側)、各列は下から上。
"""
import sys
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parent.parent
im = Image.open(root / 'assets/folder_icon.png').convert('RGBA')
if im.size != (15, 15):
    im = im.resize((15, 15), Image.LANCZOS)
data = []
for x in range(15):
    for k in range(15):
        r, g, b, a = im.getpixel((x, 14 - k))
        data += [a, b, g, r]
rows = ',\n'.join('    ' + ', '.join('0x%02X' % v for v in data[i:i + 12]) for i in range(0, len(data), 12))
(root / 'Sources/FolderIcon.cpp').write_text(f'''// 生成: tools/folder_icon.py（元画像 assets/folder_icon.png）。手で編集しない
// CTRPF のフォルダアイコン（15x15、A,B,G,R、列ごとに下から上）
#include "FolderIcon.hpp"

extern "C" unsigned char *FolderFilled; // CTRPF 0.7.4 Icons/FolderFilled.c（Icon::DrawFolder が描く画像）

namespace SW {{
namespace {{
unsigned char kFolderIcon[900] = {{
{rows}
}};
}} // namespace

void ApplyFolderIcon() {{ FolderFilled = kFolderIcon; }}
}} // namespace SW
''', encoding='utf-8')
print('ok', len(data))
