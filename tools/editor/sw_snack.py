#!/usr/bin/env python3
# Python 3 / sw_snack.py / host tool / Snack World: snack.csv + snack_faces.bin + snack_cards.bin
#
#   python3 sw_snack.py <dlc_romfs_root> <base_romfs_root> <sd_out_dir> [--png preview.png]
#
# Sources (DLC root first, base root as fallback for files):
#   data/gamedata/character/chara_param_*.cfg.bin       CHARA_PARAM_INFO   p0 param id (= RAM snack +0x08), p1 base id, p2 == 1 -> snack
#   data/gamedata/character/chara_base_*.cfg.bin        CHARA_BASE_BATTLE_INFO p0 base id, p2 card no, p3 name text,
#                                                       p8/p9 face cell col/row, p11 snapedia no, p14 tribe, p16 rare
#   data/gamedata/character/chara_dictionary_info_*.cfg.bin  CHARA_DICTIONARY_INFO p1 base id, p2 group 1人物 2モンスター 3ボス 0図鑑外
#   data/txt/ja/gamedata/chara/chara_text.cfg.bin       NOUN_INFO names ([漢字/よみ] ruby)
#   data/menu/icon_snack/icon_chr3232.xi                faces, 32x32 cells
#   data/menu/icon_snack/{cv,cb,ec,eb}NNNNNN.xi         cards 128x64 (used part 92x64), NNNNNN = card no
#
# snack.csv: param_id,group,name,flags,base_id,snap,tribe,rare,yomi,kind     (kind 1 = 人物 tab, 2 = モンスター tab)
# snack_faces.bin / snack_cards.bin: SWPK (swpk.py), key = param id (8 hex digits)
import csv, glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5cfg, l5img, swpk
from PIL import Image

RUBY = re.compile(r'\[([^/\]]*)/([^\]]*)\]')
GROUPS = {1: '人物', 2: 'モンスター', 3: 'ボス', 0: '図鑑外'}
CARD_PREFIX = {1: ['cv', 'cb', 'ec', 'eb'], 2: ['ec', 'eb', 'cv', 'cb'], 3: ['eb', 'ec', 'cv', 'cb'], 0: ['cb', 'cv', 'ec', 'eb']}
CARD_W, CARD_H = 92, 64

def one(root, pat):
    hits = sorted(glob.glob(os.path.join(root, pat)))
    return hits[-1] if hits else None

def find(roots, rel):
    for r in roots:
        p = os.path.join(r, rel)
        if os.path.exists(p):
            return p
    return None

def xi(path):
    w, h, px = l5img.decode(open(path, 'rb').read())
    im = Image.new('RGBA', (w, h)); im.putdata(px)
    return im

def snack_ids(root):
    p = one(root, 'data/gamedata/character/chara_param_*.cfg.bin')
    return [e.values for e in l5cfg.load(p) if e.name == 'CHARA_PARAM_INFO' and e.values[2] == 1]

def main(argv):
    png = None
    if '--png' in argv:
        i = argv.index('--png'); png = argv[i + 1]; del argv[i:i + 2]
    dlc, base, out = argv
    roots = [dlc, base]
    params = snack_ids(dlc)
    base_ids = {v[0] for v in snack_ids(base)}
    cb = l5cfg.load(one(dlc, 'data/gamedata/character/chara_base_*.cfg.bin'))
    bb = {e.values[0]: e.values for e in cb if e.name == 'CHARA_BASE_BATTLE_INFO'}
    dic = {e.values[1]: e.values for e in l5cfg.load(one(dlc, 'data/gamedata/character/chara_dictionary_info_*.cfg.bin'))
           if e.name == 'CHARA_DICTIONARY_INFO'}
    nouns = {e.values[0]: e.values[5] for e in l5cfg.load(find(roots, 'data/txt/ja/gamedata/chara/chara_text.cfg.bin'))
             if e.name == 'NOUN_INFO'}
    faces = xi(find(roots, 'data/menu/icon_snack/icon_chr3232.xi'))
    rows, face_sp, card_sp, miss = [], [], [], []
    for v in params:
        pid, bid = v[0], v[1]
        b = bb.get(bid)
        if not b:
            miss.append('%08X nobase' % pid); continue
        g = dic.get(bid, [0, 0, 0])[2]
        raw = nouns.get(b[3], '') or ''
        name = RUBY.sub(lambda m: m.group(1), raw).strip() or '%08X' % pid
        yomi = RUBY.sub(lambda m: m.group(2), raw).strip()
        flags = []
        if pid not in base_ids: flags.append('DLC')
        if g == 0: flags.append('図鑑外')
        rows.append(['%08X' % pid, GROUPS.get(g, str(g)), name, ' '.join(flags), '%08X' % bid,
                     str(b[11]), str(b[14]), str(b[16]), yomi, '1' if g == 1 else '2'])
        col, row = b[8], b[9]
        face_sp.append(('%08X' % pid, faces.crop((col * 32, row * 32, col * 32 + 32, row * 32 + 32))))
        card = None
        for pre in CARD_PREFIX.get(g, CARD_PREFIX[0]):
            p = find(roots, 'data/menu/icon_snack/%s%06d.xi' % (pre, b[2]))
            if p:
                card = xi(p).crop((0, 0, CARD_W, CARD_H)); break
        if card is None:
            miss.append('%s nocard %06d' % (name, b[2]))
        else:
            card_sp.append(('%08X' % pid, card))
    with open(os.path.join(out, 'snack.csv'), 'w', newline='', encoding='utf-8') as f:
        f.write('# param_id,group,name,flags,base_id,snap,tribe,rare,yomi,kind\n')
        csv.writer(f).writerows(rows)
    n1 = swpk.write(os.path.join(out, 'snack_faces.bin'), face_sp)
    n2 = swpk.write(os.path.join(out, 'snack_cards.bin'), card_sp)
    print('snack rows', len(rows), 'faces', len(face_sp), n1, 'cards', len(card_sp), n2, 'missing', miss)
    if png:
        cols = 16
        sh = Image.new('RGBA', (cols * 34, ((len(face_sp) + cols - 1) // cols) * 34), (20, 20, 30, 255))
        for k, (_, im) in enumerate(face_sp):
            sh.alpha_composite(im, ((k % cols) * 34, (k // cols) * 34))
        sh.save(png)

if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit('usage: sw_snack.py <dlc_root> <base_root> <sd_out_dir> [--png preview.png]')
    main(sys.argv[1:])
