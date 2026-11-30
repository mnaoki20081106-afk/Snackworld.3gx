#!/usr/bin/env python3
# Python 3 / l5arc.py / host tool / Level-5 ARC0 (.fa) lister + extractor with Level-5 decompression
#
#   python3 l5arc.py list    <archive.fa> [filter]
#   python3 l5arc.py extract <archive.fa> <out_dir> [filter]     # filter = substring of path
import os, struct, sys

def _huffman(src, bits):
    tree_size = (src[0] + 1) * 2
    tree_start = 0                       # node addresses are relative to the tree-size byte
    out = bytearray()
    pos = tree_size
    out_size = _huffman.size
    node = 1
    half = None
    while len(out) < out_size and pos + 4 <= len(src):
        word = struct.unpack_from('<I', src, pos); pos += 4
        word = word[0]
        for b in range(32):
            bit = (word >> (31 - b)) & 1
            nb = src[tree_start + node]
            off = nb & 0x3F
            child = (node & ~1) + off * 2 + 2
            is_data = (nb & (0x40 if bit else 0x80)) != 0
            target = child + bit
            if is_data:
                val = src[tree_start + target]
                if bits == 8:
                    out.append(val)
                else:
                    if half is None:
                        half = val & 0xF
                    else:
                        out.append(half | ((val & 0xF) << 4)); half = None
                node = 1
                if len(out) >= out_size:
                    break
            else:
                node = target
    return bytes(out[:out_size])

def _lz10(src, size):
    out = bytearray(); p = 0
    while len(out) < size:
        flags = src[p]; p += 1
        for i in range(8):
            if len(out) >= size:
                break
            if flags & (0x80 >> i):
                b0, b1 = src[p], src[p + 1]; p += 2
                n = (b0 >> 4) + 3
                d = (((b0 & 0xF) << 8) | b1) + 1
                for _ in range(n):
                    out.append(out[-d])
            else:
                out.append(src[p]); p += 1
    return bytes(out[:size])

def _rle(src, size):
    out = bytearray(); p = 0
    while len(out) < size:
        f = src[p]; p += 1
        if f & 0x80:
            n = (f & 0x7F) + 3; out += bytes([src[p]]) * n; p += 1
        else:
            n = (f & 0x7F) + 1; out += src[p:p + n]; p += n
    return bytes(out[:size])

def decompress(data):
    head = struct.unpack_from('<I', data, 0)[0]
    method, size = head & 7, head >> 3
    body = data[4:]
    if method == 0:
        return body[:size]
    if method == 1:
        return _lz10(body, size)
    if method in (2, 3):
        _huffman.size = size
        return _huffman(body, 4 if method == 2 else 8)
    if method == 4:
        return _rle(body, size)
    if method == 5:
        import zlib
        return zlib.decompress(body)[:size]
    raise ValueError('unknown compression %d' % method)

class Arc0:
    def __init__(self, path):
        self.f = open(path, 'rb')
        h = self.f.read(0x48)
        if h[:4] != b'ARC0':
            raise ValueError('not ARC0')
        (self.dir_off, self.dirhash_off, self.file_off, self.name_off, self.data_off) = struct.unpack_from('<5I', h, 4)
        self.dir_count, self.dirhash_count, self.file_count = struct.unpack_from('<HHI', h, 0x18)
        dirs = self._table(self.dir_off, self.dirhash_off)
        files = self._table(self.file_off, self.name_off)
        names = self._table(self.name_off, self.data_off)
        self.entries = []
        for i in range(self.dir_count):
            crc, first_dir, dcount, first_file, fcount, fname_off, dname_off = struct.unpack_from('<IHhHHII', dirs, i * 0x14)
            dname = self._cstr(names, dname_off)
            for j in range(fcount):
                fcrc, noff, foff, fsize = struct.unpack_from('<4I', files, (first_file + j) * 0x10)
                fname = self._cstr(names, fname_off + noff)
                self.entries.append((dname + fname, self.data_off + foff, fsize))

    def _table(self, start, end):
        self.f.seek(start)
        return decompress(self.f.read(end - start))

    @staticmethod
    def _cstr(buf, off):
        e = buf.find(b'\0', off)
        raw = buf[off:e]
        try:
            return raw.decode('shift_jis')
        except UnicodeDecodeError:
            return raw.decode('utf-8', 'replace')

    def read(self, entry):
        _, off, size = entry
        self.f.seek(off)
        return self.f.read(size)

def main():
    a = sys.argv[1:]
    if len(a) < 2:
        sys.exit(__doc__ if __doc__ else 'usage: list|extract')
    arc = Arc0(a[1])
    if a[0] == 'list':
        flt = a[2] if len(a) > 2 else ''
        for p, off, size in arc.entries:
            if flt in p:
                print('%10d  %s' % (size, p))
    elif a[0] == 'extract':
        out = a[2]; flt = a[3] if len(a) > 3 else ''
        n = 0
        for e in arc.entries:
            if flt not in e[0]:
                continue
            dst = os.path.join(out, e[0].lstrip('/'))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, 'wb') as f:
                f.write(arc.read(e))
            n += 1
        print('extracted', n)

if __name__ == '__main__':
    main()
