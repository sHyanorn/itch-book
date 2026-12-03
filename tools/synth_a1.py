#!/usr/bin/env python3
"""Writes a synthetic day whose book messages fail A1 with kinds unknown reference and other
locate (PROTOCOL.md 4.2), to show how R-b aligns their rows (PROTOCOL.md 5.5).

Usage: synth_a1.py OUT.gz

Two symbols, A1SYM (locate 1) and OTHER (locate 2), in a whole session (O, S, Q, M, E, C); compare
both. A1SYM gets, each followed by a normal Add: an E, a D, a U and a C on references never added
(kind 1, no reference has a row); an X on an order an E used up (kind 1, MeatPy still holds the
reference and writes a row); and an E under A1SYM's locate on an order of OTHER (kind 2,
martinobdl/ITCH writes its row under OTHER). Run on this file, `tools/compare.py` should find A1SYM
met, with 6 rows unpaired for martinobdl/ITCH and 4 for MeatPy, and OTHER stopped at the row that
martinobdl/ITCH wrote for the kind-2 message.
"""

import gzip
import struct
import sys

A1SYM, OTHER = 1, 2
NAMES = {A1SYM: b"A1SYM   ", OTHER: b"OTHER   "}


def frame(payload):
    return struct.pack(">H", len(payload)) + payload


def head(mtype, locate, ts):
    return mtype + struct.pack(">HH", locate, 0) + ts.to_bytes(6, "big")


class Day:
    def __init__(self):
        self.ts = 0
        self.out = []

    def put(self, mtype, locate, body):
        self.ts += 1
        self.out.append(frame(head(mtype, locate, self.ts) + body))
        return self

    def system(self, code):
        return self.put(b"S", 0, code)

    def directory(self, locate):
        return self.put(b"R", locate, NAMES[locate] + b"QN" + struct.pack(">I", 100)
                        + b"NC  PN 1N" + struct.pack(">I", 0) + b"N")

    def trading(self, locate):
        return self.put(b"H", locate, NAMES[locate] + b"T" + b"\0" + b"    ")

    def add(self, locate, ref, side, shares, price):
        return self.put(b"A", locate, struct.pack(">Q", ref) + side + struct.pack(">I", shares)
                        + NAMES[locate] + struct.pack(">I", price))

    def executed(self, locate, ref, shares):
        return self.put(b"E", locate, struct.pack(">QIQ", ref, shares, self.ts + 1))

    def executed_with_price(self, locate, ref, shares, price):
        return self.put(b"C", locate, struct.pack(">QIQ", ref, shares, self.ts + 1) + b"Y"
                        + struct.pack(">I", price))

    def cancel(self, locate, ref, shares):
        return self.put(b"X", locate, struct.pack(">QI", ref, shares))

    def delete(self, locate, ref):
        return self.put(b"D", locate, struct.pack(">Q", ref))

    def replace(self, locate, old, new, shares, price):
        return self.put(b"U", locate, struct.pack(">QQII", old, new, shares, price))


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    d = Day().system(b"O").directory(A1SYM).directory(OTHER).system(b"S").system(b"Q")
    d.trading(A1SYM).trading(OTHER)
    d.add(A1SYM, 1, b"B", 100, 1_000_000).add(A1SYM, 2, b"S", 50, 1_010_000)
    d.add(OTHER, 101, b"B", 30, 500_000).add(OTHER, 102, b"S", 30, 510_000)
    d.executed(A1SYM, 900, 10).add(A1SYM, 3, b"B", 10, 1_005_000)  # kind 1
    d.executed(A1SYM, 3, 10)  # uses order 3 up; this book and martinobdl/ITCH remove it
    d.cancel(A1SYM, 3, 1).add(A1SYM, 4, b"S", 20, 1_020_000)  # kind 1; MeatPy has a row
    d.delete(A1SYM, 901).add(A1SYM, 5, b"B", 5, 990_000)  # kind 1
    d.replace(A1SYM, 902, 903, 5, 1_000_000).add(A1SYM, 6, b"S", 5, 1_030_000)  # kind 1
    d.executed_with_price(A1SYM, 904, 5, 1_000_000).add(A1SYM, 7, b"B", 5, 980_000)  # kind 1
    d.executed(A1SYM, 101, 5).add(A1SYM, 8, b"S", 5, 1_040_000)  # kind 2: OTHER's order
    d.add(OTHER, 103, b"B", 10, 490_000)
    d.system(b"M").system(b"E").system(b"C")
    with gzip.open(sys.argv[1], "wb") as f:
        f.write(b"".join(d.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
