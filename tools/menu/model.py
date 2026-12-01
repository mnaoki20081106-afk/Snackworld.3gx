"""tools/menu/menu.json（今の 3gx のメニュー。Sources/main.cpp と合わせて手で更新する）から baseline.json を作る。"""
import json, os
d = os.path.dirname(os.path.abspath(__file__))
m = json.load(open(os.path.join(d, 'menu.json'), encoding='utf-8'))
json.dump(m, open(os.path.join(d, 'baseline.json'), 'w', encoding='utf-8'), ensure_ascii=False)
def cnt(l): return sum(1 + (cnt(x["children"]) if x["kind"] == "folder" else 0) for x in l)
print(cnt(m["items"]))
