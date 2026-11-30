#!/usr/bin/env python3
# Python 3 / l5cfg.py / host tool / Level-5 cfg.bin reader + Snack World jara table builder
#
#   python3 l5cfg.py dump  <file.cfg.bin> [out.csv]        # every entry, every param
#   python3 l5cfg.py find  <romfs_dir> <ENTRY_NAME>         # which files contain an entry name
#   python3 l5cfg.py jara  <romfs_dir> <out_dir> [--lang ja]
#   python3 l5cfg.py selftest
#
# The jara command writes jara.csv / waza.csv / break.csv / omake.csv for the CTRPF editor
# (format: id_hex,category,name,flags,extra...). Entry-name mapping is in TABLES below and is a
# first guess from the code.bin strings; adjust after looking at `dump` output.

import csv, os, struct, sys, zlib

T_STR, T_INT, T_FLT = 0, 1, 2

class Entry:
    __slots__ = ('crc', 'name', 'types', 'values')
    def __init__(self, crc, name, types, values):
        self.crc, self.name, self.types, self.values = crc, name, types, values
    def ints(self):
        return [v for t, v in zip(self.types, self.values) if t == T_INT]
    def strs(self):
        return [v for t, v in zip(self.types, self.values) if t == T_STR and v]

def _cstr(buf, off):
    end = buf.find(b'\0', off)
    raw = buf[off:end if end >= 0 else len(buf)]
    for enc in ('utf-8', 'shift_jis'):
        try:
            return raw.decode(enc)
        except UnicodeDecodeError:
            pass
    return raw.decode('utf-8', 'replace')

def parse(data):
    if len(data) < 0x10:
        raise ValueError('too small')
    count, st_off, st_len, st_cnt = struct.unpack_from('<4I', data, 0)
    if st_off > len(data) or st_off + st_len > len(data):
        raise ValueError('bad header')
    strings = data[st_off:st_off + st_len]
    pos = 0x10
    raw = []
    for _ in range(count):
        crc, n = struct.unpack_from('<IB', data, pos)
        tbytes = (n + 3) // 4
        types = []
        for i in range(n):
            b = data[pos + 5 + i // 4]
            types.append((b >> ((i % 4) * 2)) & 3)
        hdr = 1 + tbytes
        hdr = (hdr + 3) & ~3
        vpos = pos + 4 + hdr
        vals = []
        for i in range(n):
            u = struct.unpack_from('<I', data, vpos + 4 * i)[0]
            t = types[i]
            if t == T_STR:
                vals.append(None if u == 0xFFFFFFFF or u >= len(strings) else _cstr(strings, u))
            elif t == T_FLT:
                vals.append(struct.unpack('<f', struct.pack('<I', u))[0])
            else:
                vals.append(u)
        raw.append((crc, types, vals))
        pos = vpos + 4 * n
        if pos > st_off:
            raise ValueError('entry table overruns string table')
    names = {}
    kpos = (st_off + st_len + 0xF) & ~0xF
    if kpos + 0x10 <= len(data):
        ksize, kcount, kstr_off, kstr_len = struct.unpack_from('<4I', data, kpos)
        if kcount < 0x100000 and kpos + kstr_off + kstr_len <= len(data):
            kstr = data[kpos + kstr_off:kpos + kstr_off + kstr_len]
            for i in range(kcount):
                c, so = struct.unpack_from('<II', data, kpos + 0x10 + 8 * i)
                names[c] = _cstr(kstr, so)
    return [Entry(c, names.get(c, '%08X' % c), t, v) for c, t, v in raw]

def load(path):
    with open(path, 'rb') as f:
        return parse(f.read())

def walk_cfg(root):
    for d, _, fs in os.walk(root):
        for fn in fs:
            if fn.endswith('.cfg.bin'):
                yield os.path.join(d, fn)

def fmt(t, v):
    if t == T_INT:
        return '%08X' % v
    if t == T_FLT:
        return repr(v)
    return '' if v is None else v

def cmd_dump(path, out=None):
    rows = [[e.name, '%08X' % e.crc] + [('s:', 'i:', 'f:', '?:')[t] + fmt(t, v) for t, v in zip(e.types, e.values)]
            for e in load(path)]
    w = csv.writer(open(out, 'w', newline='', encoding='utf-8-sig') if out else sys.stdout)
    w.writerows(rows)

def cmd_find(root, name):
    crc = zlib.crc32(name.encode()) & 0xFFFFFFFF
    for p in walk_cfg(root):
        try:
            es = load(p)
        except Exception:
            continue
        n = sum(1 for e in es if e.crc == crc or e.name == name)
        if n:
            print('%6d  %s' % (n, os.path.relpath(p, root)))

# ---- Snack World jara tables ----
# out_file: list of (ENTRY_NAME, category_label or None, category_param_index or None)
TABLES = {
    'jara.csv':  [('ITEM_WEAPON', 'WEAPON', None), ('ITEM_USING', 'USING', None)],
    'waza.csv':  [('ITEM_TECHNIC', None, None)],          # GUESS: jara waza
    'break.csv': [('ITEM_TECHNIC', None, None)],          # GUESS: same list; split once the break flag param is known
    'omake.csv': [('ITEM_JYARA_POWER', None, None), ('ITEM_SKILL', 'SKILL', None)],  # GUESS
}
DEFINING = {n for v in TABLES.values() for n, _, _ in v}

def build_text_map(root, lang):
    text = {}
    for p in walk_cfg(root):
        rel = p.replace('\\', '/')
        if '/txt/' not in rel or ('/%s/' % lang) not in rel:
            continue
        try:
            es = load(p)
        except Exception:
            continue
        for e in es:
            ints, strs = e.ints(), e.strs()
            if ints and strs and ints[0] not in text:
                text[ints[0]] = strs[0].replace('\n', ' ')
    return text

def cmd_jara(root, outdir, lang='ja'):
    os.makedirs(outdir, exist_ok=True)
    files = {}
    for p in walk_cfg(root):
        try:
            files[p] = load(p)
        except Exception:
            pass
    text = build_text_map(root, lang)

    # every int value used outside the defining entries and text files => "referenced"
    refs = {}
    for p, es in files.items():
        if '/txt/' in p.replace('\\', '/'):
            continue
        for e in es:
            if e.name in DEFINING:
                continue
            for v in e.ints():
                refs.setdefault(v, set()).add(os.path.basename(p))

    for out, specs in TABLES.items():
        rows, seen = [], set()
        for ename, label, cat_idx in specs:
            for p, es in files.items():
                for e in es:
                    if e.name != ename or not e.ints():
                        continue
                    ints = e.ints()
                    iid = ints[0]
                    if iid in seen:
                        continue
                    seen.add(iid)
                    name = next((text[v] for v in ints[1:] if v in text), None) or text.get(iid) or ''
                    cat = label or ''
                    if cat_idx is not None and cat_idx < len(e.values):
                        cat = '%s_%s' % (ename, fmt(e.types[cat_idx], e.values[cat_idx]))
                    flags = []
                    if not name:
                        flags.append('noname')
                    if iid not in refs:
                        flags.append('unused?')
                    extra = [('s:', 'i:', 'f:', '?:')[t] + fmt(t, v) for t, v in zip(e.types, e.values)]
                    rows.append(['%08X' % iid, cat or ename, name or ('%08X' % iid), ' '.join(flags),
                                 os.path.basename(p)] + extra)
        with open(os.path.join(outdir, out), 'w', newline='', encoding='utf-8') as f:
            f.write('# id,category,name,flags,source,params... (generated by l5cfg.py)\n')
            csv.writer(f).writerows(rows)
        print('%-10s %5d rows' % (out, len(rows)))

# ---- self test: build a cfg.bin in the same layout and read it back ----
def _write(entries):
    strtab, soff = b'', {}
    def s(x):
        nonlocal strtab
        if x not in soff:
            soff[x] = len(strtab)
            strtab += x.encode() + b'\0'
        return soff[x]
    body = b''
    for name, params in entries:
        types = [t for t, _ in params]
        tb = bytearray((len(types) + 3) // 4)
        for i, t in enumerate(types):
            tb[i // 4] |= t << ((i % 4) * 2)
        hdr = bytes([len(types)]) + bytes(tb)
        hdr += b'\0' * (((len(hdr) + 3) & ~3) - len(hdr))
        vals = b''.join(struct.pack('<I', s(v) if t == T_STR else v) if t != T_FLT else struct.pack('<f', v)
                        for t, v in params)
        body += struct.pack('<I', zlib.crc32(name.encode()) & 0xFFFFFFFF) + hdr + vals
    st_off = 0x10 + len(body)
    pad = b'\0' * (((st_off + len(strtab) + 0xF) & ~0xF) - (st_off + len(strtab)))
    names = sorted({n for n, _ in entries})
    kstr, kents = b'', b''
    for n in names:
        kents += struct.pack('<II', zlib.crc32(n.encode()) & 0xFFFFFFFF, len(kstr))
        kstr += n.encode() + b'\0'
    key = struct.pack('<4I', 0x10 + len(kents) + len(kstr), len(names), 0x10 + len(kents), len(kstr)) + kents + kstr
    hdr = struct.pack('<4I', len(entries), st_off, len(strtab), len(soff))
    return hdr + body + strtab + pad + key

def cmd_selftest():
    ents = [('ITEM_WEAPON_LIST_BEG', [(T_INT, 2)]),
            ('ITEM_WEAPON', [(T_INT, 0xA3A68AA8), (T_INT, 0x11111111), (T_FLT, 1.5), (T_STR, 'w001')]),
            ('ITEM_WEAPON', [(T_INT, 0xDEADBEEF), (T_INT, 5), (T_INT, 6), (T_INT, 7), (T_INT, 8), (T_STR, 'w002')]),
            ('ITEM_WEAPON_LIST_END', [])]
    es = parse(_write(ents))
    assert [e.name for e in es] == [n for n, _ in ents], [e.name for e in es]
    assert es[1].values[0] == 0xA3A68AA8 and abs(es[1].values[2] - 1.5) < 1e-6 and es[1].values[3] == 'w001'
    assert es[2].values[:5] == [0xDEADBEEF, 5, 6, 7, 8] and es[2].values[5] == 'w002'
    assert es[3].values == []
    print('selftest ok')

if __name__ == '__main__':
    a = sys.argv[1:]
    if not a:
        print(__doc__ or open(__file__).read().split('\n\n')[0]); sys.exit(1)
    if a[0] == 'dump':
        cmd_dump(a[1], a[2] if len(a) > 2 else None)
    elif a[0] == 'find':
        cmd_find(a[1], a[2])
    elif a[0] == 'jara':
        lang = a[a.index('--lang') + 1] if '--lang' in a else 'ja'
        cmd_jara(a[1], a[2], lang)
    elif a[0] == 'selftest':
        cmd_selftest()
    else:
        sys.exit('unknown command')
