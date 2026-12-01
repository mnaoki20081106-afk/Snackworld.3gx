#!/usr/bin/env python3
# Python 3 / sw_chara_waza.py / host tool / Snack World: which techniques each character uses
#
#   python3 l5arc.py extract dlc_archive_a.fa dlc data/gamedata/
#   python3 sw_chara_waza.py dlc/data/gamedata/character/chara_param_*.cfg.bin data/jara/snack.csv data/jara/chara_waza.csv
#
# CHARA_PARAM_INFO: value 0 = param id (snack.csv param_id), values 14..37 and 43 = HACKSLASH_TECHNIC ids
# (checked: every non-zero value there is a technic id; e.g. ゴーレム -> アタック / ガード / ぶちかまし / 大回転アタック /
# ゴーレムスマッシャー). Output rows: param_id,group,name,,technic ids... (only characters in snack.csv)
import csv, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5cfg

TECH_COLS = list(range(14, 38)) + [43]

def main(cfg, snack_csv, out):
    info = {e.values[0]: e for e in l5cfg.load(cfg) if e.name == 'CHARA_PARAM_INFO'}
    rows = []
    with open(snack_csv, encoding='utf-8') as f:
        for r in csv.reader(f):
            if not r or r[0].startswith('#'):
                continue
            e = info.get(int(r[0], 16))
            if e is None:
                continue
            ids = []
            for i in TECH_COLS:
                v = e.values[i] if i < len(e.values) else 0
                if isinstance(v, int) and v not in (0, 0xFFFFFFFF) and '%08X' % v not in ids:
                    ids.append('%08X' % v)
            rows.append([r[0], r[1], r[2], ''] + ids)
    with open(out, 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('# param_id,group,name,flags,technic ids (CHARA_PARAM_INFO values 14..37, 43)\n')
        for r in rows:
            f.write(','.join(r) + '\n')
    print(len(rows), 'characters')

if __name__ == '__main__':
    main(*sys.argv[1:4])
