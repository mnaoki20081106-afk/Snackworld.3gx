#!/usr/bin/env python3
# Python 3 / sw_fashion.py / host tool / Snack World: fashion.csv + fashion_icons.bin for the Fashion Editor
#
#   python3 sw_fashion.py <dlc_root> <rom_root> <out_dir> [--png preview.png]
#   roots: fa から取り出したフォルダ（l5arc.py extract）。DLC が先、カートリッジが後
#     data/gamedata/item/item_config*  data/txt/ja/gamedata/item/item_text_ja*  data/txt/ja/gamedata/system_text*
#     data/menu/icon_item/item_NNNN.xi  data/menu/base_icon00.xa
#
# fashion.csv: id,部位,名前,印,レア度,よみ,図鑑No,ブランドNo,ブランド,アイコン,種類(マスター +0xC),系統
# 列は ITEM_HELMET / ITEM_ARMOR / ITEM_ACCESSORY とも同じ:
#   p0 ID, p2 名前, p4 種類, p7+p8*32+1 アイコン, p11 レア度, p15 ブランド, p33 図鑑No, p21 系統（item_fashion_type_NN）, p22.. テーマカラー（色はゲームのマスターから読む）
import csv, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5cfg, swpk, sw_icons, sw_tables
from PIL import Image

KINDS = [('ITEM_HELMET', 'あたま'), ('ITEM_ARMOR', 'からだ'), ('ITEM_ACCESSORY', 'アクセサリー')]
STYLES = ['', 'エレガント', 'カジュアル', 'クール', 'スポーティー', 'スマート', 'ナチュラル', 'フォーマル', 'フューチャー', 'ポップ', 'ワーク']
ITEM = 'data/gamedata/item/item_config*.cfg.bin'

def main(argv):
    png = None
    if '--png' in argv:
        i = argv.index('--png'); png = argv[i + 1]; del argv[i:i + 2]
    dlc, rom, out = argv
    es = l5cfg.load(sw_tables.one(dlc, ITEM))
    old = {e.values[0] for e in l5cfg.load(sw_tables.one(rom, ITEM)) if e.name in dict(KINDS)}
    names = sw_tables.nouns(sw_tables.one(dlc, 'data/txt/ja/gamedata/item/item_text_ja*.cfg.bin'))
    brands = next((sw_tables.brand_names(r) for r in (dlc, rom)
                   if os.path.exists(os.path.join(r, 'data/txt/ja/gamedata/system_text.cfg.bin'))), {})
    rows = []
    for kind, part in KINDS:
        items = [e.values for e in es if e.name == kind]
        for v in sorted(items, key=lambda v: v[33]):
            text = names.get(v[2], '')
            rows.append(['%08X' % v[0], part, sw_tables.base(text), '' if v[0] in old else 'DLC', v[11],
                         sw_tables.yomi(text), v[33], v[15], brands.get(v[15], ''), v[7] + v[8] * 32 + 1, v[4], STYLES[v[21]]])
    with open(os.path.join(out, 'fashion.csv'), 'w', encoding='utf-8', newline='') as f:
        f.write('# id,part,name,flags,rarity,yomi,snap_no,brand_id,brand,icon,type,style\n')
        csv.writer(f, lineterminator='\n').writerows(rows)

    circ = sw_icons.circles([dlc, rom])
    cells, missing = [], []
    C, S, I = sw_icons.CELL, sw_icons.CIRCLE, sw_icons.ICON
    for r in rows:
        cell = Image.new('RGBA', (C, C), (0, 0, 0, 0))
        cell.alpha_composite(circ[r[4]], ((C - S) // 2,) * 2)
        p = sw_icons.find([dlc, rom], 'data/menu/icon_item/item_%04d.xi' % r[9])
        if p:
            im = sw_icons.xi_image(open(p, 'rb').read()).resize((I, I), Image.LANCZOS)
            cell.alpha_composite(im, ((C - I) // 2,) * 2)
        else:
            missing.append(r[2])
        cells.append((r[0], cell))
    n = swpk.write(os.path.join(out, 'fashion_icons.bin'), cells)
    print('rows', len(rows), {p: sum(r[1] == p for r in rows) for _, p in KINDS}, 'bytes', n, 'missing icons', missing)
    if png:
        cols = 24
        sheet = Image.new('RGBA', (cols * C, -(-len(cells) // cols) * C), (237, 244, 203, 255))
        for k, (_, c) in enumerate(cells):
            sheet.alpha_composite(c, (k % cols * C, k // cols * C))
        sheet.save(png)

if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit(__doc__ or 'usage: sw_fashion.py <dlc_root> <rom_root> <out_dir> [--png preview.png]')
    main(sys.argv[1:])
