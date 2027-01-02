#!/usr/bin/env python3
"""新しい版を dist/ に置く。既定のブランチ（main）に push すると、3DS の「3gxを更新」に届く（Mana.3gx と同じ方式）。

使い方: python3 tools/publish.py "更新内容（3DS に出る。短く）"

先に VERSION を新しい版に書き換え、make VERSION=その版 と tools/ext/updater/build.sh でビルドしておく。
dist/<版>/<名前>.3gx と dist/latest・dist/releases（新しい順に 10 件）を書く。
変換辞書（dict/）と data/ の中身は、リポジトリのものをそのまま配る。
"""
import datetime, hashlib, json, os, re, shutil, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
HEAD = open(os.path.join(ROOT, 'Includes', 'Plugin.hpp'), encoding='utf-8').read()
NAME, REPO = (re.search(r'#define %s "(.*)"' % k, HEAD)[1] for k in ('PLUGIN_NAME', 'PLUGIN_REPO'))
REPO = os.environ.get('REPO', REPO)
if not REPO:
    raise SystemExit('menu.json の repo（持ち主/リポジトリ）が空')
RAW = 'https://raw.githubusercontent.com/' + REPO + '/HEAD/'
at = lambda *p: os.path.join(ROOT, *p)

if len(sys.argv) != 2:
    raise SystemExit(__doc__)
notes = sys.argv[1].strip()
if len(notes.splitlines()) > 7 or any(len(l) > 30 for l in notes.splitlines()):
    raise SystemExit('更新内容は 7 行まで、1 行 30 文字まで（3DS の画面に収める）')
tag = open(at('VERSION')).read().strip()
key = lambda t: tuple(map(int, re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)', t).groups()))
listing = at('dist', 'releases')
old = json.load(open(listing, encoding='utf-8')) if os.path.exists(listing) else []
if any(key(r['tag_name']) >= key(tag) for r in old):
    raise SystemExit(f'{tag} は {old[0]["tag_name"]} より新しくない（VERSION を書き換える）')
plugin = open(at(NAME + '.3gx'), 'rb').read()
if plugin[:4] != b'3GX$' or tag.encode() + b'\0' not in plugin:
    raise SystemExit(f'{NAME}.3gx が {tag} のビルドではない')

os.makedirs(at('dist', tag), exist_ok=True)
shutil.copyfile(at(NAME + '.3gx'), at('dist', tag, NAME + '.3gx'))
if plugin[-32:-28] != b'SWPK' or b'updater\0' not in plugin[-32 - 16 * 8:]:
    raise SystemExit('3gx にアップデーターが付いていない（tools/pack.py）')

def asset(path, src):   # path = 3DS での置き場所（3gx から）、src = リポジトリの中の場所
    data = open(at(src), 'rb').read()
    return {'name': os.path.basename(path), 'path': path, 'size': len(data),
            'digest': 'sha256:' + hashlib.sha256(data).hexdigest(), 'browser_download_url': RAW + src}

assets = [asset(NAME + '.3gx', f'dist/{tag}/{NAME}.3gx'), asset('kanji-list.txt', 'dict/kanji-list.txt')]
for d, _, fs in sorted(os.walk(at('data'))):   # data/ の中身は、そのままの形で 3gx の横に置かれる
    for f in sorted(fs):
        p = os.path.relpath(os.path.join(d, f), at('data'))
        assets.append(asset(p, 'data/' + p))
now = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
new = {'tag_name': tag, 'name': tag, 'draft': False, 'prerelease': False, 'published_at': now, 'assets': assets, 'body': notes}
for name, value in (('latest', new), ('releases', ([new] + old)[:10])):
    with open(at('dist', name), 'w', encoding='utf-8') as f:
        json.dump(value, f, ensure_ascii=False, separators=(',', ':'))
print(tag, 'を dist/ に置いた。まとめてコミットして main に push する')
