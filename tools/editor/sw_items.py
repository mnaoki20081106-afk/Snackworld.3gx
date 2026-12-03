#!/usr/bin/env python3
# Python 3 / sw_items.py / host tool / Snack World: item ID -> name table for the CTRPF plugin (items.csv)
#
#   python3 sw_items.py out/items.csv  <item_config.cfg.bin> <item_text_ja.cfg.bin>  [<base_item_config> <base_item_text>]
#
# Every ITEM_* definition in item_config (weapon / helmet / armor / accessory / using / consume / material /
# important / battle / flag manage): values[0] = item ID (master +0), values[2] = name text ID, values[4] = type
# (master +0xC: 0x0A jara, 0x14 helmet, 0x1E armor, 0x28 accessory, 0x32 drink/cologne, 0x3C consume, 0x46 material,
#  0x50 important, 0x5A battle, 0x64 flag). Names come from NOUN_INFO of item_text (ruby stripped).
# With the base (cartridge) pair, IDs only in the base are kept too, and IDs missing there are flagged "DLC".
# Output: id,category,name,flags,type(hex),yomi
import csv, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5cfg
from sw_tables import base, yomi, nouns

KINDS = [  # (cfg entry, category label)
    ('ITEM_WEAPON', 'ジャラ'), ('ITEM_USING', 'ドリンク・コロン'), ('ITEM_HELMET', 'ヘルメット'),
    ('ITEM_ARMOR', 'アーマー'), ('ITEM_ACCESSORY', 'アクセサリー'), ('ITEM_CONSUME', '消費アイテム'),
    ('ITEM_MATERIAL', '素材'), ('ITEM_IMPORTANT', 'だいじなもの'), ('ITEM_BATTLE', 'バトルアイテム'),
    ('ITEM_FLAG_MANAGE', 'フラグ'),
]

def read(cfg, txt):
    es = l5cfg.load(cfg)
    no = nouns(txt)
    out = {}
    for kind, label in KINDS:
        for e in es:
            if e.name != kind:
                continue
            v = e.values
            raw = no.get(v[2], '')
            out[v[0]] = [label, base(raw) or '%08X' % v[0], '' if raw else 'noname', '%02X' % (v[4] & 0xFF), yomi(raw)]
    return out

def main(a):
    if len(a) not in (3, 5):
        sys.exit(__doc__ or 'usage: sw_items.py out.csv cfg text [base_cfg base_text]')
    cur = read(a[1], a[2])
    old = read(a[3], a[4]) if len(a) == 5 else None
    rows = []
    for i, r in cur.items():
        flags = r[2]
        if old is not None and i not in old:
            flags = (flags + ' DLC').strip()
        rows.append(['%08X' % i, r[0], r[1], flags, r[3], r[4]])
    if old is not None:
        for i, r in old.items():
            if i not in cur:
                rows.append(['%08X' % i, r[0], r[1], (r[2] + ' base-only').strip(), r[3], r[4]])
    order = {lab: n for n, (_, lab) in enumerate(KINDS)}
    rows.sort(key=lambda r: (order.get(r[1], 99), r[5] or r[2]))
    with open(a[0], 'w', newline='', encoding='utf-8') as f:
        f.write('# id,category,name,flags,type(master+0xC),yomi\n')
        csv.writer(f).writerows(rows)
    print('items.csv %d rows' % len(rows))

if __name__ == '__main__':
    main(sys.argv[1:])
