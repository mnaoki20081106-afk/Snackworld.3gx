#!/usr/bin/env python3
# Python 3 / sw_tables.py / host tool / Snack World: build editor CSVs from extracted RomFS
#
#   python3 l5arc.py extract archive_a.fa ex data/gamedata/
#   python3 l5arc.py extract archive_a.fa ex data/txt/ja/gamedata/
#   python3 sw_tables.py ex out_dir [--base base_ex]
#   --base: older RomFS (e.g. the cartridge). IDs missing there get the flag "DLC".
#
# Output (UTF-8, editor format id,category,name,flags,extra...):
#   jara.csv   ITEM_WEAPON + ITEM_USING (+ code-only IDs), category = rarity
#   waza.csv   every HACKSLASH_TECHNIC (last column = icon number p4): jara waza tables, then everything else (enemy/boss/unused)
#   break.csv  jara break tables
#   omake.csv  ITEM_SKILL tables (bonus powers), then remaining SKILL_CONFIG entries
#   unused_names.csv  item names that exist only as text (no item definition), for reference
import csv, glob, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5cfg

RUBY = re.compile(r'\[([^/\]]*)/([^\]]*)\]')

def base(s):
    return RUBY.sub(lambda m: m.group(1), s or '').replace('\\n', ' ').strip()

def yomi(s):
    return RUBY.sub(lambda m: m.group(2), s or '').replace('\\n', ' ').strip()

JARA_TYPE = {1: 'ソード', 2: 'アックス', 3: 'ボウ', 4: 'スタッフ', 5: 'ナイフ', 6: 'スピア', 10: 'シールド',
             150: 'ランチャー', 151: '扇', 20: 'ドリンク', 30: 'コロン'}

# Ver.5 魔王ワザ tables (魔斬スラッシュ / 魔撃ブレイク / 魔刃ストライク / 魔閃ジャベリン / 魔弓ショット / 魔弾ジェノサイド).
# No jara points at them, but they are real (not cut) techniques.
# Their HACKSLASH_TECHNIC p4 is 1..6, but the icons are the magenta set w126..w131 of rpg_common00 002.xi (p4 + 125),
# matched by shape against w1/w7/... on the sheet (not traced in code).
MAOU_ICON_BASE = 125
MAOU_WAZA_TABLES = {0xC629990A, 0xC73EA638, 0xB6C118F0, 0xDB2CA9B2, 0x07800E70, 0x7478E442}

# Parameter positions per cfg layout (detected by parameter count).
#   cartridge item_config_0.09.20: WEAPON 36 / USING 34 params
#   DLC       item_config_3.00.00: WEAPON 43 / USING 41 params (5 extra values after p26, 2 extra hashes)
WEAPON_LAYOUT = {36: dict(power=13, omake=27, jp=30, waza=34, brk=35, snap=28),
                 43: dict(power=13, omake=32, jp=37, waza=41, brk=42, snap=33)}
USING_LAYOUT = {34: dict(power=13, omake=27, snap=28), 41: dict(power=13, omake=32, snap=33)}
# icon: data/menu/icon_item/item_%04u = p7 + p8*32 + 1 (code.bin 0x6D9210: master+0x10 + master+0x11*32 + 1)
ICON_X, ICON_PAGE = 7, 8
# rarity: p11 (0..4) rises with power/sell price in both layouts; cartridge uses 0-3, DLC adds 4.
# Displayed as ★(p11+1). p8 is a different grouping (kept in the CSV as "p8").
RARITY_P = 11
RARITY_NAMES = ['プチレア', 'レア', 'グレートレア', 'スーパーグレートレア', 'レジェンドレア']
def rarity_label(r):
    return RARITY_NAMES[r] if 0 <= r < len(RARITY_NAMES) else 'レア度%d' % r

def brand_names(root):
    # system_text: TEXT_INFO run starting at "ノーブランド" = brand 1, 2, 3 ... (p15)
    p = os.path.join(root, 'data/txt/ja/gamedata/system_text.cfg.bin')
    es = [e for e in l5cfg.load(p) if e.name == 'TEXT_INFO']
    i = next(k for k, e in enumerate(es) if e.values[2] == 'ノーブランド')
    out = {}
    for n, e in enumerate(es[i:i + 14], start=1):
        out[n] = base(e.values[2])
    return out

# Jara IDs that exist only in code.bin (Update build).
CODE_ONLY = [
    (0x15B50770, 'ロケットランチャー(推定)', 'code.bin 0x3FC18C / hsForceWeaponGet'),
]

def nouns(path):
    if not os.path.exists(path):
        return {}
    return {e.values[0]: e.values[5] for e in l5cfg.load(path) if e.name == 'NOUN_INFO' and len(e.values) > 5}

def one(root, pattern):
    hits = sorted(glob.glob(os.path.join(root, pattern), recursive=True))
    if not hits:
        sys.exit('missing: ' + pattern)
    return hits[-1]

BASE_IDS = None   # {file: set(ids)} from --base build

def write(path, rows, header):
    key = os.path.basename(path)
    if BASE_IDS is not None and key in BASE_IDS:
        for r in rows:
            if r[0] not in BASE_IDS[key]:
                r[3] = (r[3] + ' DLC').strip()
    with open(path, 'w', newline='', encoding='utf-8') as f:
        f.write('# ' + header + '\n')
        csv.writer(f).writerows(rows)
    print('%-18s %5d rows' % (os.path.basename(path), len(rows)))

def main(root, out):
    os.makedirs(out, exist_ok=True)
    ic = l5cfg.load(one(root, 'data/gamedata/item/item_config_*.cfg.bin'))
    tech = [e for e in l5cfg.load(one(root, 'data/gamedata/battle/hackslash_technic_[0-9]*.cfg.bin'))
            if e.name == 'HACKSLASH_TECHNIC_INFO']
    skill = [e for e in l5cfg.load(one(root, 'data/gamedata/skill/skill_[0-9]*.cfg.bin')) if e.name == 'SKILL_CONFIG_INFO']
    tx = os.path.join(root, 'data/txt/ja/gamedata')
    inoun = nouns(os.path.join(tx, 'item/item_text_ja.cfg.bin'))
    tnoun = nouns(os.path.join(tx, 'battle/hackslash_technic_text_ja.cfg.bin'))
    snoun = nouns(os.path.join(tx, 'skill/skill_text_ja.cfg.bin'))

    by = lambda n: [e for e in ic if e.name == n]
    brands = brand_names(root)
    skmap = {e.values[0]: e for e in skill}
    techmap = {e.values[0]: e for e in tech}
    def sname(sid):
        s = skmap.get(sid)
        return base(snoun.get(s.values[1], '')) if s else ''
    def tname(tid):
        t = techmap.get(tid)
        return base(tnoun.get(t.values[1], '')) if t else ''

    # ---- technic tables (waza / break) ----
    it = by('ITEM_TECHNIC')
    tables = {}
    for t, r in zip(by('ITEM_TECHNIC_TABLE'), by('ITEM_TECHNIC_TABLE_REF_TECHNIC')):
        s, c = r.values
        tables[t.values[0]] = [(e.values[0], e.values[1]) for e in it[s:s + c]]
    # ---- skill tables (bonus power) ----
    isk = by('ITEM_SKILL')
    stables = {}
    for t, r in zip(by('ITEM_SKILL_TABLE'), by('ITEM_SKILL_TABLE_REF_SKILL')):
        s, c = r.values
        stables[t.values[0]] = [(e.values[0], e.values[1]) for e in isk[s:s + c]]

    # ---- jara ----
    W, WR, WS = by('ITEM_WEAPON'), by('ITEM_WEAPON_REF_WEAPON_SKILL'), by('ITEM_WEAPON_SKILL')
    wrefs = iter(WR)
    used_refs = 0
    waza_owner, break_owner, omake_owner = {}, {}, {}
    used_name_ids = set()
    jara_rows = []
    for kind, recs in (('WEAPON', W), ('USING', by('ITEM_USING'))):
        for e in recs:
            v = e.values
            lay = (WEAPON_LAYOUT if kind == 'WEAPON' else USING_LAYOUT).get(len(v))
            if lay is None:
                sys.exit('unknown %s layout: %d params' % (kind, len(v)))
            used_name_ids.add(v[2])
            tname_ = JARA_TYPE.get(v[5], 'type%d' % v[5])
            stats = v[22:27]
            dummy = v[9] == 0 and len(set(stats)) == 1 and stats[0] == 8   # cartridge placeholder "ソード"
            special = v[9] == 0 and not dummy                                # event / special jara (no catalogue No.)
            busters = []
            if kind == 'WEAPON' and len(set(stats)) > 1:                       # flat stats => no buster ref row
                s_, c_ = next(wrefs).values
                used_refs += 1
                busters = [sname(x.values[0]) or '%08X' % x.values[0] for x in WS[s_:s_ + c_]]
            waza_t = v[lay['waza']] if 'waza' in lay else 0
            break_t = v[lay['brk']] if 'brk' in lay else 0
            omake_t = v[lay['omake']]
            power, jp = v[lay['power']], (v[lay['jp']] if 'jp' in lay else 0)
            name = base(inoun.get(v[2], '')) or ('%08X' % v[0])
            owner = name if special else tname_          # special jara get their own category
            for tid, d in ((waza_t, waza_owner), (break_t, break_owner), (omake_t, omake_owner)):
                if tid and not dummy:
                    d.setdefault(tid, [])
                    if owner not in d[tid]:
                        d[tid].append(owner)
            flags = []
            if dummy:
                flags.append('unused')
            if special:
                flags.append('special')
            if kind == 'USING':
                flags.append('USING')
            if dummy:
                cat = '没・ダミー'
            elif special:
                cat = '特殊(図鑑外)'
            elif kind == 'USING':
                cat = 'ドリンク・コロン ' + rarity_label(v[RARITY_P])
            else:
                cat = 'ジャラ ' + rarity_label(v[RARITY_P])
            jara_rows.append(['%08X' % v[0], cat, '%s (%s)' % (name, tname_), ' '.join(flags),
                              rarity_label(v[RARITY_P]), str(power), str(jp), '/'.join(busters),
                              tname_, yomi(inoun.get(v[2], '')), '%08X' % waza_t, '%08X' % break_t,
                              '%08X' % omake_t, 'No.%d' % v[9], 'p8=%d' % v[8],
                              str(v[lay['snap']]), str(v[RARITY_P]), str(v[15]),
                              brands.get(v[15], 'ブランド%d' % v[15]), str(v[ICON_X] + v[ICON_PAGE] * 32 + 1)])
    if used_refs != len(WR):
        print('warning: buster refs used %d of %d' % (used_refs, len(WR)))
    have = {r[0] for r in jara_rows}
    for cid, nm, src in CODE_ONLY:
        if '%08X' % cid in have:
            continue
        jara_rows.append(['%08X' % cid, '没・コード内のみ', nm, 'unused code-only', '', '', '', '', '', '', '', '', '', src,
                          '', '0', '0', '0', '', '0'])
    jara_rows.sort(key=lambda r: (r[1], r[2]))
    write(os.path.join(out, 'jara.csv'), jara_rows,
          'id,category(rarity=p11),name,flags,rarity,power(p13 推定),jp(推定),buster,type,yomi,waza_table,break_table,omake_table,no,p8,snap_no,rarity_idx,brand_id,brand,icon')

    # ---- waza / break ----
    def tech_rows(table_ids, owner, label):
        rows, seen = [], set()
        for tid in table_ids:
            who = '/'.join(owner.get(tid, ['?']))
            for xid, w in tables[tid]:
                if xid in seen:
                    continue
                rows.append(['%08X' % xid, '%s:%s' % (label, who), tname(xid) or '%08X' % xid, '',
                             'weight=%d' % w, yomi(tnoun.get(techmap[xid].values[1], '')) if xid in techmap else '',
                             str(techmap[xid].values[4]) if xid in techmap else ''])
                seen.add(xid)
        return rows, seen
    waza_ids = [t for t in tables if t in waza_owner]
    break_ids = [t for t in tables if t in break_owner]
    waza_rows, wseen = tech_rows(waza_ids, waza_owner, 'わざ')
    break_rows, bseen = tech_rows(break_ids, break_owner, 'ブレイク')
    for t in tables:
        if t not in waza_owner and t not in break_owner:   # tables no jara points at
            if t in MAOU_WAZA_TABLES:                      # Ver.5 魔王ワザ: given at runtime, not via a jara's waza table
                r, s = tech_rows([t], {t: ['%08X' % t]}, '魔王ワザ')
                waza_rows += [[x[0], '魔王ワザ', x[2], ''] + x[4:] for x in r]; wseen |= s
                continue
            r, s = tech_rows([t], {t: ['%08X' % t]}, '没テーブル')
            waza_rows += [x[:3] + ['unused'] + x[4:] for x in r]; wseen |= s
    for e in tech:
        if e.values[0] in wseen or e.values[0] in bseen:
            continue
        n = base(tnoun.get(e.values[1], ''))
        waza_rows.append(['%08X' % e.values[0], 'その他(敵・ボス・没) 区分%02d' % e.values[4], n or '%08X' % e.values[0],
                          'other' + ('' if n else ' noname'), '', yomi(tnoun.get(e.values[1], '')), str(e.values[4])])
    maou_ids = {'%08X' % xid for t in MAOU_WAZA_TABLES if t in tables for xid, _ in tables[t]}
    maou_names = {r[2] for r in waza_rows if r[0] in maou_ids}
    for r in waza_rows + break_rows:                     # same names under other IDs (enemy copies) get the same icons
        if (r[0] in maou_ids or r[2] in maou_names) and r[-1].isdigit() and 1 <= int(r[-1]) <= 6:
            r[-1] = str(int(r[-1]) + MAOU_ICON_BASE)
    write(os.path.join(out, 'waza.csv'), waza_rows, 'id,category,name,flags,weight,yomi,icon(rpg_common00 002.xi 20px n%12,n/12)')
    write(os.path.join(out, 'break.csv'), break_rows, 'id,category,name,flags,weight,yomi,icon')

    # ---- omake ----
    omake_rows, oseen = [], set()
    for tid, lst in stables.items():
        who = '/'.join(omake_owner.get(tid, [])) or '未使用テーブル'
        for sid, w in lst:
            omake_rows.append(['%08X' % sid, 'おまけ:%s' % who, sname(sid) or '%08X' % sid,
                               '' if sid in skmap else 'noskill', 'weight=%d' % w])
            oseen.add(sid)
    for e in skill:
        if e.values[0] in oseen:
            continue
        omake_rows.append(['%08X' % e.values[0], 'その他スキル(バスター・固有・没)', sname(e.values[0]) or '%08X' % e.values[0], 'other', ''])
    write(os.path.join(out, 'omake.csv'), omake_rows, 'id,category,name,flags,weight')

    # ---- item names without any item definition ----
    defined = set(used_name_ids)
    for e in ic:
        if e.name.startswith('ITEM_') and len(e.values) > 2 and e.types[2] == l5cfg.T_INT:
            defined.add(e.values[2])
    rows = [['%08X' % k, '名前のみ', base(v), 'unused name-only'] for k, v in inoun.items() if k not in defined and v]
    write(os.path.join(out, 'unused_names.csv'), rows, 'name_text_id,category,name,flags  (表示名だけ残っていてアイテム定義が無いもの。参考用)')

if __name__ == '__main__':
    args = sys.argv[1:]
    if len(args) < 2:
        sys.exit('usage: sw_tables.py <extracted_root> <out_dir> [--base <base_root>]')
    if '--base' in args:
        i = args.index('--base')
        base_root = args[i + 1]
        del args[i:i + 2]
        import tempfile
        tmp = tempfile.mkdtemp()
        main(base_root, tmp)
        BASE_IDS = {}
        for fn in os.listdir(tmp):
            with open(os.path.join(tmp, fn), encoding='utf-8') as f:
                BASE_IDS[fn] = {l.split(',', 1)[0] for l in f if l and not l.startswith('#') and 'code-only' not in l}
        print('-- base loaded --')
    main(args[0], args[1])
