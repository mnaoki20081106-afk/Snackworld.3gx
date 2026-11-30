#!/usr/bin/env python3
# Python 3 / sw_parts.py / host tool / Snack World: ui_parts.bin (small game marks used by the editor UI)
#
#   python3 sw_parts.py <dlc_romfs_root> <base_romfs_root> <out.bin> [--png preview.png]
#
# Every sprite is cut 1:1 from the ROM (no scaling):
#   tagL1..tagL11  m_cmn_d00.xa 001.xi      68x18 at (0, 20(n-1))     jara colour tag, colour id n
#   tagS1..tagS11  m_cmn_d00.xa 001.xi      48x13 at (130, 16(n-1))   small colour tag
#   heart          home_snack_00_u00.xa 000.xi (294,104)-(314,120)    full kizuna heart 20x16
#   heart0         home_snack_00_u00.xa 000.xi (296,90)-(312,102)     empty heart shape 16x12
#   orb1 / orb2    icon_item/icon_item3232.xi cell (28,28) / (1,30)   dragon heart orb, limit break 1 / 2
#   bean / beanG   icon_item/icon_item3232.xi cell (15,19) / (17,19)  dragon heart beans / beans G
#   ped0..ped5     rpg_common00.xa 002.xi   20x20 at (116+24k, 236)   technic icon base
#   wN             rpg_common00.xa 002.xi   20x20 at (20(N%12), 20(N/12))  technic icon N (HACKSLASH_TECHNIC p4)
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5img, l5xpck, swpk
from PIL import Image

def find(roots, rel):
    for r in roots:
        p = os.path.join(r, rel)
        if os.path.exists(p):
            return p
    sys.exit('missing ' + rel)

def tex(roots, rel, name=None):
    data = open(find(roots, rel), 'rb').read()
    if name:
        data = dict(l5xpck.parse(data))[name]
    w, h, px = l5img.decode(data)
    im = Image.new('RGBA', (w, h)); im.putdata(px)
    return im

def main(argv):
    png = None
    if '--png' in argv:
        i = argv.index('--png'); png = argv[i + 1]; del argv[i:i + 2]
    roots, out = argv[:2], argv[2]
    sp = []
    tags = tex(roots, 'data/menu/m_cmn_d00.xa', '001.xi')
    for n in range(1, 12):
        sp.append(('tagL%d' % n, tags.crop((0, 20 * (n - 1), 68, 20 * (n - 1) + 18))))
    for n in range(1, 12):
        sp.append(('tagS%d' % n, tags.crop((130, 16 * (n - 1), 178, 16 * (n - 1) + 13))))
    hs = tex(roots, 'data/menu/home_snack_00_u00.xa', '000.xi')
    sp.append(('heart', hs.crop((294, 104, 314, 120))))
    sp.append(('heart0', hs.crop((296, 90, 312, 102))))
    it = tex(roots, 'data/menu/icon_item/icon_item3232.xi')
    cell = lambda c, r: it.crop((c * 32, r * 32, c * 32 + 32, r * 32 + 32))
    sp += [('orb1', cell(28, 28)), ('orb2', cell(1, 30)), ('bean', cell(15, 19)), ('beanG', cell(17, 19))]
    rc = tex(roots, 'data/menu/rpg_common00.xa', '002.xi')
    for k in range(6):
        sp.append(('ped%d' % k, rc.crop((116 + 24 * k, 236, 136 + 24 * k, 256))))
    for n in range(12 * 11):
        im = rc.crop((20 * (n % 12), 20 * (n // 12), 20 * (n % 12) + 20, 20 * (n // 12) + 20))
        if im.getbbox():
            sp.append(('w%d' % n, im))
    size = swpk.write(out, sp)
    print('sprites', len(sp), 'bytes', size)
    if png:
        W = 400; x = y = rowh = 0
        sheet = Image.new('RGBA', (W, 400), (60, 60, 80, 255))
        for _, im in sp:
            if x + im.size[0] > W: x = 0; y += rowh + 2; rowh = 0
            sheet.alpha_composite(im, (x, y)); x += im.size[0] + 2; rowh = max(rowh, im.size[1])
        sheet.crop((0, 0, W, y + rowh)).save(png)

if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit('usage: sw_parts.py <dlc_root> <base_root> <out.bin> [--png preview.png]')
    main(sys.argv[1:])
