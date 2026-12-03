#!/usr/bin/env python3
# Snackworld.map -> bytes per archive / object in the final image (.text/.rodata/.data/.bss input sections)
import re, sys, collections
by_lib = collections.Counter(); by_obj = collections.Counter()
sec = None
pend = None
for line in open(sys.argv[1], errors='replace'):
    m = re.match(r'^ (\.(text|rodata|data|bss)[^\s]*)\s*$', line)
    if m: pend = m.group(1); continue
    m = re.match(r'^ (\.(?:text|rodata|data|bss)\S*)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)', line)
    if m and (m.group(1) or pend):
        size = int(m.group(3), 16); src = m.group(4)
        pend = None
        if size == 0 or int(m.group(2), 16) == 0: continue
        lib = re.sub(r'\(.*\)$', '', src).split('/')[-1]
        if not lib.endswith('.a'): lib = 'own code (' + ('editor' if '/editor/' in src or 'editor' in src else 'other') + ')'
        by_lib[lib] += size; by_obj[src.split('/')[-1]] += size
    else:
        pend = None
tot = sum(by_lib.values())
out = ['total %d KB' % (tot // 1024)] + ['%6d KB  %s' % (v // 1024, k) for k, v in by_lib.most_common(20)]
out += ['--- top objects'] + ['%6d KB  %s' % (v // 1024, k) for k, v in by_obj.most_common(25)]
print('::notice title=memory map::' + '%0A'.join(out))
