#!/usr/bin/env python3
# Python 3 / l5img.py / host tool / Level-5 IMGC (.xi) decoder (ETC1 / ETC1A4 / RGBA8888 / RGB565 / RGBA4444)
#   python3 l5img.py in.xi out.png
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5arc

_ETC_MOD = [(2, 8), (5, 17), (9, 29), (13, 42), (18, 60), (24, 80), (33, 106), (47, 183)]

def _clamp(v):
    return 0 if v < 0 else 255 if v > 255 else v

def _etc1_block(w):
    """w = 64-bit block value (already in standard big-endian bit order). Returns 16 RGB tuples, index = x*4+y."""
    hi, lo = w >> 32, w & 0xFFFFFFFF
    flip = (hi >> 0) & 1
    diff = (hi >> 1) & 1
    cw1, cw2 = (hi >> 5) & 7, (hi >> 2) & 7
    if diff:
        r1, g1, b1 = (hi >> 27) & 31, (hi >> 19) & 31, (hi >> 11) & 31
        dr, dg, db = (hi >> 24) & 7, (hi >> 16) & 7, (hi >> 8) & 7
        dr, dg, db = [x - 8 if x > 3 else x for x in (dr, dg, db)]
        r2, g2, b2 = r1 + dr, g1 + dg, b1 + db
        ex5 = lambda c: (c << 3) | (c >> 2)
        c1 = tuple(ex5(c & 31) for c in (r1, g1, b1))
        c2 = tuple(ex5(c & 31) for c in (r2, g2, b2))
    else:
        c1 = tuple(((hi >> s) & 15) * 17 for s in (28, 20, 12))
        c2 = tuple(((hi >> s) & 15) * 17 for s in (24, 16, 8))
    out = [None] * 16
    for x in range(4):
        for y in range(4):
            i = x * 4 + y
            second = (y >= 2) if flip else (x >= 2)
            base, cw = (c2, cw2) if second else (c1, cw1)
            msb = (lo >> (16 + i)) & 1
            lsb = (lo >> i) & 1
            small, big = _ETC_MOD[cw]
            m = [small, big, -small, -big][(msb << 1) | lsb]
            out[i] = tuple(_clamp(c + m) for c in base)
    return out

def _decode_tile(fmt, tile):
    """Returns 64 RGBA tuples for one 8x8 tile in raster order."""
    px = [(0, 0, 0, 0)] * 64
    if fmt in (0x1B, 0x1C):
        bsz = 16 if fmt == 0x1C else 8
        for b in range(4):
            bx, by = (b >> 1) * 4, (b & 1) * 4          # verified against item_0002 (Crystal Sword)
            o = b * bsz
            alpha = None
            if fmt == 0x1C:
                alpha = struct.unpack_from('<Q', tile, o)[0]
                o += 8
            w = struct.unpack_from('<Q', tile, o)[0]
            rgb = _etc1_block(w)
            for x in range(4):
                for y in range(4):
                    i = x * 4 + y
                    a = ((alpha >> (i * 4)) & 15) * 17 if alpha is not None else 255
                    px[(by + x) * 8 + bx + y] = rgb[i] + (a,)   # ETC index i = x*4+y lands transposed
        return px
    # linear formats are stored in 3DS Z-order inside the tile
    order = [0, 1, 8, 9, 2, 3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27,
             4, 5, 12, 13, 6, 7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31]
    order = order + [o + 32 for o in order]
    for k in range(64):
        p = order[k]
        if fmt == 0x00:
            a, b, g, r = tile[k * 4:k * 4 + 4]; px[p] = (r, g, b, a)
        elif fmt == 0x04:
            v = struct.unpack_from('<H', tile, k * 2)[0]
            px[p] = (((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31, 255)
        elif fmt == 0x01:
            v = struct.unpack_from('<H', tile, k * 2)[0]
            px[p] = (((v >> 12) & 15) * 17, ((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17)
        else:
            raise ValueError('format %#x not supported' % fmt)
    return px

def decode(data):
    if data[:4] != b'IMGC':
        raise ValueError('not IMGC')
    fmt = data[0x0A]
    tile_bytes, width, height = struct.unpack_from('<HHH', data, 0x0E)
    hsize = struct.unpack_from('<H', data, 0x08)[0]
    t1, t2, i1 = struct.unpack_from('<III', data, 0x34)
    base = struct.unpack_from('<I', data, 0x1C)[0] if hsize == 0x30 else 0x48
    table = l5arc.decompress(data[base:base + t1])
    image = l5arc.decompress(data[base + t2:base + t2 + i1])   # table area is padded to t2
    if table[:4] == b'\x53\x04\x00\x00' or struct.unpack_from('<I', table, 0)[0] & 0xFFFF == 0x0453:
        entries = [struct.unpack_from('<i', table, 8 + 4 * k)[0] for k in range((len(table) - 8) // 4)]
    else:
        entries = [struct.unpack_from('<h', table, 2 * k)[0] for k in range(len(table) // 2)]
    tw = (width + 7) // 8
    th = (height + 7) // 8
    rgba = [(0, 0, 0, 0)] * (tw * 8 * th * 8)
    W = tw * 8
    for t in range(min(len(entries), tw * th)):
        e = entries[t]
        if e < 0 or (e + 1) * tile_bytes > len(image):
            continue
        tile = _decode_tile(fmt, image[e * tile_bytes:(e + 1) * tile_bytes])
        tx, ty = (t % tw) * 8, (t // tw) * 8
        for k in range(64):
            rgba[(ty + k // 8) * W + tx + k % 8] = tile[k]
    return width, height, [rgba[y * W + x] for y in range(height) for x in range(width)]

if __name__ == '__main__':
    from PIL import Image
    w, h, px = decode(open(sys.argv[1], 'rb').read())
    im = Image.new('RGBA', (w, h)); im.putdata(px); im.save(sys.argv[2])
    print(w, h)
