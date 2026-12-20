#!/usr/bin/env python3
"""The 78 tarot drawings CrossDeck draws, as a file the Dessen Tarot reads.

    python3 tools/gen_tarot_file.py TabletopRws.h out.dat

The drawings are CrossDeck's own (src/apps_local/tabletop/TabletopRws.h,
Pamela Colman Smith's 1909 line art), inflated and turned into the bitmap
format dsn_bitmap draws (a clear bit is ink, rows MSB first, padded to a
byte). They are kept unpacked, so the app needs no inflater:

    "DSNTAR1\\0"                  8 bytes
    u16 cards, u16 sizes           little-endian (78, 2: big then spread)
    per size, per card: u32 offset, u16 w, u16 h
    the bitmaps
"""
import re
import struct
import sys
import zlib

src, out = sys.argv[1:3]
text = open(src).read()
arrays = {m.group(1): bytes(int(v) for v in m.group(2).split(","))
          for m in re.finditer(r"static const uint8_t (kRws_\w+)\[\] = \{([0-9, ]+)\};", text)}

sizes = []
for size in ("big", "spread"):
    m = re.search(r"static const Packed kRws_%s\[\] = \{(.*?)\};\n" % size, text, re.S)
    cards = re.findall(r"\{(\d+), (\d+), sizeof\((kRws_\w+)\), kRws_\w+\}", m.group(1))
    sizes.append([(int(w), int(h), arrays[name]) for w, h, name in cards])
assert all(len(s) == 78 for s in sizes), [len(s) for s in sizes]

n, k = 78, len(sizes)
offset = 12 + k * n * 8
table, blobs = b"", b""
for cards in sizes:
    for w, h, packed in cards:
        ink = zlib.decompress(packed)
        stride = (w + 7) // 8
        assert len(ink) == stride * h, (w, h, len(ink))
        bits = bytes(~b & 0xFF for b in ink)  # 1 for ink there; 1 for paper here
        table += struct.pack("<IHH", offset + len(blobs), w, h)
        blobs += bits
open(out, "wb").write(b"DSNTAR1\0" + struct.pack("<HH", n, k) + table + blobs)
print(f"{out}: {n} cards in {k} sizes, {12 + len(table) + len(blobs)} bytes", file=sys.stderr)
