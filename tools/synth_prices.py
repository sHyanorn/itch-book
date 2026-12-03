#!/usr/bin/env python3
"""Writes the synthetic file of PROTOCOL.md 5.5: prices covering every digit position up to
200,000.0000, to check that compare.py prints prices as martinobdl/ITCH does.

Usage: synth_prices.py OUT.gz

One symbol, PRICES, locate 1, in a whole session (O, S, Q, M, E, C). Each price is added as a
one-share order and deleted again, on alternating sides, so the row after each Add shows that price
at level 1. Every row must agree when the three implementations run on the file.
"""

import gzip
import random
import struct
import sys

LOCATE = 1
SYMBOL = b"PRICES  "
MAX_PRICE = 2_000_000_000  # 200,000.0000


def prices():
    out = set()
    for k in range(10):
        for d in range(1, 10):
            out.add(d * 10**k)
        out.add(10**k - 1 if k else 1)  # all nines, e.g. 9999.9999
        out.add(int("123456789"[: k + 1]))  # every position set
        out.add(10**k + 5 * 10 ** max(k - 7, 0))  # a 5 just past six significant digits
    rng = random.Random(20191230)
    out.update(rng.randint(1, MAX_PRICE) for _ in range(5000))
    out.update(rng.randint(1, 20_000_000) * 100 for _ in range(5000))  # whole cents
    out.update(rng.randint(1, 10_000) for _ in range(1000))  # sub-dollar, four decimals
    out.update({MAX_PRICE, MAX_PRICE - 1, 99_995_000, 99_999_950, 100_000_000, 100_000_100})
    return sorted(p for p in out if 1 <= p <= MAX_PRICE)


def frame(payload):
    return struct.pack(">H", len(payload)) + payload


def head(mtype, locate, ts):
    return mtype + struct.pack(">HH", locate, 0) + ts.to_bytes(6, "big")


def system(code, ts):
    return frame(head(b"S", 0, ts) + code)


def main():
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    ts = 1
    out = [system(b"O", ts)]
    out.append(frame(head(b"R", LOCATE, ts) + SYMBOL + b"QN" + struct.pack(">I", 100)
                     + b"NC  PN 1N" + struct.pack(">I", 0) + b"N"))
    for code in (b"S", b"Q"):
        ts += 1
        out.append(system(code, ts))
    out.append(frame(head(b"H", LOCATE, ts) + SYMBOL + b"T" + b"\0" + b"    "))
    for i, price in enumerate(prices(), start=1):
        side = b"B" if i % 2 else b"S"
        ts += 1
        out.append(frame(head(b"A", LOCATE, ts) + struct.pack(">Q", i) + side
                         + struct.pack(">I", 1) + SYMBOL + struct.pack(">I", price)))
        ts += 1
        out.append(frame(head(b"D", LOCATE, ts) + struct.pack(">Q", i)))
    for code in (b"M", b"E", b"C"):
        ts += 1
        out.append(system(code, ts))
    with gzip.open(sys.argv[1], "wb") as f:
        f.write(b"".join(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
