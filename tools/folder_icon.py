#!/usr/bin/env python3
"""assets/folder_icon.svg (15x15) -> Sources/FolderIcon.cpp, assets/folder_icon.png

SVG は <path> 1 つ、M h v H V Z と整数だけ。色（fill）が初期値になる。
CTRPF 0.7.4 の Icon::DrawImg の並び: 1 ピクセル 4 バイト (A, B, G, R)、列ごと (x が外側)、各列は下から上。
"""
import re
from pathlib import Path
from PIL import Image

N = 15
root = Path(__file__).resolve().parent.parent
svg = (root / 'assets/folder_icon.svg').read_text(encoding='utf-8')
fill = re.search(r'fill="#([0-9A-Fa-f]{6})"', svg)[1].upper()
d = re.search(r'\sd="([^"]+)"', svg)[1]
assert not re.search(r'[^MhvHVZz\d\s,.-]', d) and '.' not in d, 'M h v H V Z と整数だけ'

walls, x, y, start = [], 0, 0, (0, 0)      # walls: 縦の辺 (x, 上, 下, 向き)
def line(nx, ny):
    global x, y
    if ny != y: walls.append((x, min(y, ny), max(y, ny), 1 if ny > y else -1))
    assert nx == x or ny == y, '縦と横の線だけ'
    x, y = nx, ny
for c, args in re.findall(r'([MhvHVZz])([^MhvHVZz]*)', d):
    v = [int(n) for n in re.findall(r'-?\d+', args)]
    if c == 'M': line(*start) if walls else None; x, y = start = tuple(v)
    elif c in 'Zz': line(*start)
    else:
        for n in v: line(*{'h': (x + n, y), 'H': (n, y), 'v': (x, y + n), 'V': (x, n)}[c])
line(*start)
inside = lambda px, py: sum(w for wx, a, b, w in walls if wx <= px and a <= py < b) != 0    # nonzero
rows = [sum(inside(px, py) << px for px in range(N)) for py in range(N)]

im = Image.new('RGBA', (N, N))
for py in range(N):
    for px in range(N):
        if rows[py] >> px & 1: im.putpixel((px, py), (*bytes.fromhex(fill), 255))
im.save(root / 'assets/folder_icon.png')
(root / 'Sources/FolderIcon.cpp').write_text(f'''// 生成: tools/folder_icon.py（元画像 assets/folder_icon.svg）。手で編集しない
#include "FolderIcon.hpp"

extern "C" unsigned char *FolderFilled; // CTRPF 0.7.4 Icons/FolderFilled.c（Icon::DrawFolder が描く画像）

namespace SW {{
using CTRPluginFramework::Color;

const Color kFolderDefault(0x{fill}FF);

void SetFolderColor(const Color &color) {{
    // 上の行から。ビット 0 = 左端
    static const u16 rows[{N}] = {{{', '.join('0x%04X' % r for r in rows)}}};
    static unsigned char icon[{N * N * 4}];     // A, B, G, R。列ごとに下から上
    unsigned char *p = icon;
    for (int x = 0; x < {N}; x++)
        for (int y = {N - 1}; y >= 0; y--) {{
            *p++ = rows[y] >> x & 1 ? 255 : 0;
            *p++ = color.b;
            *p++ = color.g;
            *p++ = color.r;
        }}
    FolderFilled = icon;
}}
}} // namespace SW
''', encoding='utf-8')
print('\n'.join(''.join('#' if r >> px & 1 else '.' for px in range(N)) for r in rows))
