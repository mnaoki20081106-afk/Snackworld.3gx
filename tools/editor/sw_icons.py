#!/usr/bin/env python3
# Python 3 / sw_icons.py / host tool / Snack World: build jara_icons.bin (rarity circle + jara icon) for the editor
#
#   python3 sw_icons.py <jara.csv> <out.bin> <romfs_root> [<romfs_root2> ...] [--png preview.png]
#   roots: extracted RomFS dirs (DLC first, cartridge second). Needs
#     data/menu/icon_item/item_NNNN.xi          (jara icons, NNNN = csv "icon" column)
#     data/menu/base_icon00.xa                   (rarity circles atlas, XPCK -> 000.xi)
#
# jara_icons.bin: SWPK sprite pack (swpk.py), key = jara id as 8 hex digits, 44x44 RGBA.
# Sizes follow the in-game Snapedia list: circle 40 px, icon 38 px, cell 44 px (circle at offset 2).
import csv, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5img, l5xpck, swpk
from PIL import Image, ImageOps

CELL = 44
CIRCLE = 40
ICON = 38

# base_icon00.xa 000.xi: 36x72 half circles. Left column = right halves, right column = left halves.
# Order = rarity p11 0..4: プチレア grey, レア gold, グレートレア light green, スーパーグレートレア pink, レジェンドレア purple.
HALVES = [(0, 0), (0, 74), (0, 148), (92, 0), (92, 74)]

def find(roots, rel):
    for r in roots:
        p = os.path.join(r, rel)
        if os.path.exists(p):
            return p
    return None

def xi_image(data):
    w, h, px = l5img.decode(data)
    im = Image.new('RGBA', (w, h)); im.putdata(px)
    return im

def circles(roots):
    p = find(roots, 'data/menu/base_icon00.xa')
    if not p:
        sys.exit('base_icon00.xa not found')
    atlas = xi_image(dict(l5xpck.parse(open(p, 'rb').read()))['000.xi'])
    out = []
    for x, y in HALVES:
        h = atlas.crop((x, y, x + 36, y + 72))
        c = Image.new('RGBA', (72, 72), (0, 0, 0, 0))
        if x == 0:
            c.paste(ImageOps.mirror(h), (0, 0)); c.paste(h, (36, 0))
        else:
            c.paste(h, (0, 0)); c.paste(ImageOps.mirror(h), (36, 0))
        out.append(c.resize((CIRCLE, CIRCLE), Image.LANCZOS))
    return out

def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

def main(argv):
    png = None
    if '--png' in argv:
        i = argv.index('--png'); png = argv[i + 1]; del argv[i:i + 2]
    csv_path, out_path, roots = argv[0], argv[1], argv[2:]
    rows = []
    with open(csv_path, encoding='utf-8') as f:
        for r in csv.reader(l for l in f if not l.startswith('#')):
            if len(r) >= 20 and r[19].isdigit() and int(r[19]) > 0:
                rows.append((int(r[0], 16), int(r[16] or 0), int(r[19]), r[2]))
    circ = circles(roots)
    cells, missing = [], []
    for jid, rar, icon, name in rows:
        cell = Image.new('RGBA', (CELL, CELL), (0, 0, 0, 0))
        cell.alpha_composite(circ[min(max(rar, 0), 4)], ((CELL - CIRCLE) // 2, (CELL - CIRCLE) // 2))
        p = find(roots, 'data/menu/icon_item/item_%04d.xi' % icon)
        if p:
            im = xi_image(open(p, 'rb').read()).resize((ICON, ICON), Image.LANCZOS)
            cell.alpha_composite(im, ((CELL - ICON) // 2, (CELL - ICON) // 2))
        else:
            missing.append(name)
        cells.append((jid, cell))
    n = swpk.write(out_path, [('%08X' % jid, cell) for jid, cell in cells])
    print('cells', len(cells), 'bytes', n, 'missing icons', missing)
    if png:
        cols = 12
        sheet = Image.new('RGBA', (cols * CELL, ((len(cells) + cols - 1) // cols) * CELL), (237, 244, 203, 255))
        for k, (_, c) in enumerate(cells):
            sheet.alpha_composite(c, ((k % cols) * CELL, (k // cols) * CELL))
        sheet.save(png)

if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit('usage: sw_icons.py <jara.csv> <out.bin> <romfs_root>... [--png preview.png]')
    main(sys.argv[1:])
