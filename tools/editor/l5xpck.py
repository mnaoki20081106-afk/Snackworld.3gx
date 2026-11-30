#!/usr/bin/env python3
# Python 3 / l5xpck.py / host tool / Level-5 XPCK (.xa / .xc / .xr) lister + extractor
#   python3 l5xpck.py list    <file.xa>
#   python3 l5xpck.py extract <file.xa> <out_dir>
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5arc

def parse(data):
    if data[:4] != b'XPCK':
        raise ValueError('not XPCK')
    cnt_flags, info_off, name_off, data_off, info_size, name_size = struct.unpack_from('<6H', data, 4)
    count = cnt_flags & 0xFFF
    info_off *= 4; name_off *= 4; data_off *= 4; name_size *= 4
    names = l5arc.decompress(data[name_off:name_off + name_size])
    out = []
    for i in range(count):
        crc, noff, offlo, sizelo, offhi, sizehi = struct.unpack_from('<IHHHBB', data, info_off + 12 * i)
        off = ((offhi << 16) | offlo) * 4
        size = (sizehi << 16) | sizelo
        end = names.find(b'\0', noff)
        name = names[noff:end].decode('ascii', 'replace')
        out.append((name, data[data_off + off:data_off + off + size]))
    return out

if __name__ == '__main__':
    a = sys.argv[1:]
    items = parse(open(a[1], 'rb').read())
    if a[0] == 'list':
        for n, d in items:
            print('%8d %s' % (len(d), n))
    else:
        os.makedirs(a[2], exist_ok=True)
        for n, d in items:
            open(os.path.join(a[2], n), 'wb').write(d)
        print('extracted', len(items))
