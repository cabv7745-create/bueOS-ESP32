"""Pack or inspect data-only bueOS themes (Python standard library)."""
import struct
import zlib
from pathlib import Path

HEADER = struct.Struct('<8sIIHHHBBBB2x')


def color(value):
    r, g, b = bytes.fromhex(value.removeprefix('#'))
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def encode(colors, wall, speed, custom, ginger, payload):
    if len(payload) != 15548 or not 0 <= wall <= 2 or not 1 <= speed <= 20:
        raise ValueError('Invalid theme dimensions or animation settings')
    args = (*colors, wall, speed, int(custom), int(ginger))
    meta = HEADER.pack(b'BUEOSUX4', len(payload), 0, *args)
    return HEADER.pack(b'BUEOSUX4', len(payload), zlib.crc32(meta[16:] + payload), *args) + payload


def azapa():
    fields = [('Azapa', 24), ('Flappy', 12), ('Clock', 12), ('Settings', 12)]
    payload = b''.join(text.encode().ljust(n, b'\0') for text, n in fields) + bytes(15488)
    return encode(tuple(map(color, ('#161916', '#A4C639', '#303430'))), 0, 4, False, True, payload)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description='Generate the Azapa Gingerbread theme')
    parser.add_argument('output', type=Path)
    parser.parse_args().output.write_bytes(azapa())
