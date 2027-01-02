#!/usr/bin/env python3
"""3gx の後ろに、使う時だけ読むファイルを付ける（3gx 1 つで配れるように）。Sources/Pack.cpp が読む。
使い方: python3 tools/pack.py <3gx> <版>     ext/updater.bin と pack/ の中身（名前は拡張子なしで 7 文字まで）を付ける。何度やっても同じ"""
import glob, os, struct, sys
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
path, build = sys.argv[1:]
d = open(path, 'rb').read()
if d[-32:-28] == b'SWPK':                          # 前に付けた分を外す
    n = struct.unpack_from('<I', d, len(d) - 4)[0]
    d = d[:struct.unpack_from('<I', d, len(d) - 32 - 16 * n + 8)[0]] if n else d[:-32]
files = [f for f in [ROOT + '/ext/updater.bin'] + sorted(glob.glob(ROOT + '/pack/*')) if os.path.isfile(f)]
d += bytes(-len(d) % 16)
items = b''
for f in files:
    b = open(f, 'rb').read(); name = os.path.splitext(os.path.basename(f))[0].encode()
    assert len(name) < 8 and len(files) <= 8, name
    items += struct.pack('<8sII', name, len(d), len(b)); d += b + bytes(-len(b) % 16)
d += items + struct.pack('<4s24sI', b'SWPK', build.encode()[:23], len(files))
open(path, 'wb').write(d)
print('3gx に付けた:', ' '.join(os.path.basename(f) for f in files) or 'なし', len(d))
