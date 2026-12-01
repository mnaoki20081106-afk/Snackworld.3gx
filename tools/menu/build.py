#!/usr/bin/env python3
"""tools/menu: claude.ai のメニュー編集ページ（アーティファクト 2d68a69c-74e0-47a7-baf5-4f9f87f0ec81）を作る。保存は layout/main（db）。
python3 tools/menu/model.py で baseline.json（今の 3gx のメニュー）を作ってから、これを実行する。"""
import json, os
d = os.path.dirname(os.path.abspath(__file__))
t = open(os.path.join(d, 'app.template.html'), encoding='utf-8').read()
icons = json.dumps(json.load(open(os.path.join(d, 'icons.json')))).replace('<', '\\u003c')
base = json.dumps(json.load(open(os.path.join(d, 'baseline.json'))), ensure_ascii=False).replace('<', '\\u003c')
out = os.path.join(d, 'index.html')
open(out, 'w', encoding='utf-8').write(t.replace('__ICONS__', icons).replace('__BASELINE__', base))
print('wrote', os.path.normpath(out))
