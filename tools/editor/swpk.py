#!/usr/bin/env python3
# Python 3 / swpk.py / host tool / writer for the editor's sprite packs (*.bin on SD)
#
# SWPK v1 (little endian):
#   0x00 'SWPK'  0x04 u16 version=1  0x06 u16 0  0x08 u32 count  0x0C u32 0
#   0x10 count * { char key[24] (NUL padded, ASCII), u16 w, u16 h, u32 offset }
#   offset -> w*h RGBA8888 (bytes R,G,B,A), row-major, straight alpha
import struct

def write(path, sprites):
    """sprites: list of (key, PIL.Image RGBA)."""
    head = struct.pack('<4sHHII', b'SWPK', 1, 0, len(sprites), 0)
    base = len(head) + 32 * len(sprites)
    table, data = b'', b''
    for key, im in sprites:
        k = key.encode('ascii')
        assert len(k) < 24, key
        im = im.convert('RGBA')
        table += struct.pack('<24sHHI', k, im.size[0], im.size[1], base + len(data))
        data += im.tobytes()
    with open(path, 'wb') as f:
        f.write(head + table + data)
    return len(head) + len(table) + len(data)
