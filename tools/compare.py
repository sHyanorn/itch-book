#!/usr/bin/env python3
"""Compares this book's rows with the two reference implementations (PROTOCOL.md section 5).

Usage:
  compare.py --check CHECK_JSON --dump DUMP_JSON --ours DIR --martinobdl DIR --meatpy DIR
             --out SUMMARY_JSON [--details PATH] SYMBOL...

Inputs, per symbol: DIR/SYMBOL.csv from `itchbook dump` (depth 5), whose report is DUMP_JSON;
martinobdl/ITCH's `*_SYMBOL_book_5.csv` and `*_SYMBOL_message.csv` with `martinobdl-runs.jsonl`
from scripts/martinobdl.sh; MeatPy's SYMBOL.csv with `meatpy-runs.jsonl` from
tools/meatpy_dump.py. CHECK_JSON is `itchbook check`'s report on the same file: completeness,
the ranking, and the R-a classification after R-b (PROTOCOL.md 4.3).

The summary holds counts only. --details writes the first disagreeing rows of each symbol, which
are row-level data and stay on this computer (DATA.md).
"""

import argparse
import glob
import json
import os
import sys

DEPTH = 5
LEVEL_FIELDS = 4 * DEPTH  # bid price, bid shares, ask price, ask shares per level
HIGH_PRICE = 100_000_000  # 10,000.0000 with four implied decimals (PROTOCOL.md 5.5)
DETAILS_PER_CLASS = 20

# martinobdl/ITCH writes A for A and F, D for D and X, R for U (PROTOCOL.md 5.4).
MARTINOBDL_TYPE = {"A": "A", "F": "A", "E": "E", "C": "C", "X": "D", "D": "D", "U": "R"}

# R2 mechanisms of PROTOCOL.md 5.6: (identifier, reference, rule). A rule takes the row's context
# and says whether the row belongs to the mechanism. None is listed until the development file
# shows one.
MECHANISMS = []


def martinobdl_price(raw):
    """This book's price as martinobdl/ITCH prints it: the double raw / 10000 through an output
    stream's default six significant digits, which is printf's %g (PROTOCOL.md 5.5)."""
    return "%.6g" % (raw / 10000)


def high_priced(levels):
    return any(levels[i] and int(levels[i]) >= HIGH_PRICE for i in range(0, LEVEL_FIELDS, 2))


def agrees_martinobdl(levels, theirs):
    for i in range(LEVEL_FIELDS):
        a, b = levels[i], theirs[i]
        if a == "" or b == "":
            if a != b:
                return False
        elif i % 2 == 0:
            if martinobdl_price(int(a)) != b:
                return False
        elif int(a) != int(b):
            return False
    return True


def crossed(levels, price):
    """Whether a row's best bid is at or above its best ask; price turns a field into a number."""
    bid, ask = levels[0], levels[2]
    return bid != "" and ask != "" and price(bid) >= price(ask)


def read_rows(path):
    with open(path, newline="") as f:
        next(f)  # header
        for line in f:
            yield line.rstrip("\n").split(",")


def martinobdl_rows(book_path, message_path):
    """Joins martinobdl/ITCH's book and message files row by row and drops its P rows."""
    with open(book_path, newline="") as books, open(message_path, newline="") as messages:
        next(books)
        next(messages)
        for book, message in zip(books, messages, strict=True):
            b = book.rstrip("\n").split(",")
            m = message.rstrip("\n").split(",")
            if b[0] != m[0]:
                raise ValueError(f"{book_path}: book and message rows differ in time")
            if m[1] == "P":
                continue
            yield (m[0], m[1], m[2]), b[1:]


def read_runs(path):
    runs = {}
    if os.path.exists(path):
        with open(path) as f:
            for line in f:
                r = json.loads(line)
                if "symbol" in r:  # meatpy_dump.py's first line describes its first pass
                    runs[r["symbol"]] = r
    return runs


def one(pattern):
    found = glob.glob(pattern)
    return found[0] if len(found) == 1 else None


def has_rows(path):
    with open(path, newline="") as f:
        next(f, None)
        return next(f, None) is not None


def compare_symbol(symbol, args, martinobdl_run, meatpy_run, details, run_reasons=()):
    """run_reasons: why no symbol can be compared (completeness, a run that did not complete)."""
    s = {
        "symbol": symbol,
        "rows": 0,
        "agree": 0,
        "r2": {},
        "r2_unexplained": {"martinobdl": 0, "meatpy": 0},
        "r1": 0,
        "high_priced": {"agree": 0, "r2": 0, "r1": 0},
        "alignment_mismatch": None,
        "k3_candidates": 0,
        "k3": 0,
        "meatpy_exceptions": (meatpy_run or {}).get("exceptions", {}),
        "seconds": {
            "martinobdl": (martinobdl_run or {}).get("seconds"),
            "meatpy": (meatpy_run or {}).get("seconds"),
        },
    }
    ours_path = os.path.join(args.ours, symbol + ".csv")
    m_book = one(os.path.join(glob.escape(args.martinobdl), f"*_{glob.escape(symbol)}_book_5.csv"))
    m_msg = one(os.path.join(glob.escape(args.martinobdl), f"*_{glob.escape(symbol)}_message.csv"))
    p_path = os.path.join(args.meatpy, symbol + ".csv")
    reasons = list(run_reasons)
    if (not martinobdl_run or martinobdl_run.get("exit_status") != 0 or not m_book or not m_msg
            or not has_rows(m_book)):
        reasons.append("martinobdl/ITCH did not run to the end or wrote no rows")
    if (not meatpy_run or not meatpy_run.get("completed") or not os.path.exists(p_path)
            or not has_rows(p_path)):
        reasons.append("MeatPy did not run to the end or wrote no rows")
    if reasons:
        s["status"] = "not run"
        s["reason"] = "; ".join(reasons)
        return s

    sentinel = object()
    ours_it = read_rows(ours_path)
    m_it = martinobdl_rows(m_book, m_msg)
    p_it = read_rows(p_path)
    prev_m = prev_p = None
    shown = {"r2": 0, "r1": 0}
    while True:
        o = next(ours_it, sentinel)
        m = next(m_it, sentinel)
        p = next(p_it, sentinel)
        if o is sentinel and m is sentinel and p is sentinel:
            break
        mismatch = []
        if o is sentinel or m is sentinel or m[0] != (o[0], MARTINOBDL_TYPE[o[1]], o[2]):
            mismatch.append("martinobdl")
        if o is sentinel or p is sentinel or tuple(p[:3]) != (o[0], o[1], o[2]):
            mismatch.append("meatpy")
        if mismatch:
            s["alignment_mismatch"] = {"row": s["rows"] + 1, "references": mismatch}
            details.append({"symbol": symbol, "class": "alignment", "row": s["rows"] + 1,
                            "ours": None if o is sentinel else o,
                            "martinobdl": None if m is sentinel else list(m[0]) + m[1],
                            "meatpy": None if p is sentinel else p})
            break
        if len(o) != 5 + LEVEL_FIELDS or len(m[1]) != LEVEL_FIELDS or len(p) != 3 + LEVEL_FIELDS:
            raise ValueError(f"{symbol}: rows must hold {DEPTH} levels per side")
        s["rows"] += 1
        levels = o[5:]
        m_levels = m[1]
        p_levels = p[3:]
        if o[3] == "1":  # an E that failed A2 on this book's crossed or locked book
            s["k3_candidates"] += 1
            if (prev_m is not None and crossed(prev_m, float)
                    and prev_p is not None and crossed(prev_p, int)):
                s["k3"] += 1
        prev_m, prev_p = m_levels, p_levels
        with_m = agrees_martinobdl(levels, m_levels)
        with_p = levels == p_levels
        high = high_priced(levels)
        if with_m and with_p:
            s["agree"] += 1
            s["high_priced"]["agree"] += high
            continue
        if with_m or with_p:
            ref = "meatpy" if with_m else "martinobdl"  # the reference this book disagrees with
            context = {"ours": o, "martinobdl": m_levels, "meatpy": p_levels, "disagrees": ref}
            mech = next((mid for mid, mref, rule in MECHANISMS if mref == ref and rule(context)),
                        None)
            if mech:
                s["r2"][mech] = s["r2"].get(mech, 0) + 1
            else:
                s["r2_unexplained"][ref] += 1
            s["high_priced"]["r2"] += high
            cls = "r2"
        else:
            s["r1"] += 1
            s["high_priced"]["r1"] += high
            cls = "r1"
        if shown[cls] < DETAILS_PER_CLASS:
            shown[cls] += 1
            details.append({"symbol": symbol, "class": cls, "row": s["rows"], "ours": o,
                            "martinobdl": list(m[0]) + m_levels, "meatpy": p})
    unexplained = sum(s["r2_unexplained"].values())
    s["status"] = ("not met" if s["alignment_mismatch"] or s["r1"] or unexplained else "met")
    return s


def r_b_status(symbols):
    statuses = {s["status"] for s in symbols}
    if "not met" in statuses:
        return "not met"
    if "not run" in statuses:
        return "not run"
    return "met"


def classify_r_a(check, symbols):
    """R-a after R-b (PROTOCOL.md 4.3 and 4.5): a failure on a crossed or locked book is K3 only
    for a symbol compared in R-b whose references both show a crossed or locked book."""
    ra = check["r_a"]
    pending = {sym.get("symbol"): sym["crossed_or_locked_pending_r_b"] for sym in ra["by_symbol"]}
    confirmed = {}
    for s in symbols:
        if s["status"] == "not run" or s["alignment_mismatch"] is not None:
            continue
        if s["k3_candidates"] != pending.get(s["symbol"], 0):
            raise ValueError(f"{s['symbol']}: the dump flags {s['k3_candidates']} executions on a "
                             f"crossed book, check counts {pending.get(s['symbol'], 0)}")
        confirmed[s["symbol"]] = s["k3"]
    k3 = sum(confirmed.values())
    k4 = ra["e_messages"]["k4_if_not_k3"] + sum(pending.values()) - k3
    if not check["completed"] or check["completeness"] != "met":
        status = "not run"
    elif ra["a1_failures_total"] > 0 or k4 > 0:
        status = "not met"
    else:
        status = "met"
    return {"status": status, "a1_failures": ra["a1_failures_total"], "k3": k3, "k4": k4}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", required=True)
    ap.add_argument("--dump", required=True)
    ap.add_argument("--ours", required=True)
    ap.add_argument("--martinobdl", required=True)
    ap.add_argument("--meatpy", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--details")
    ap.add_argument("symbols", nargs="+")
    args = ap.parse_args()
    with open(args.check) as f:
        check = json.load(f)
    with open(args.dump) as f:
        dump = json.load(f)
    m_runs = read_runs(os.path.join(args.martinobdl, "martinobdl-runs.jsonl"))
    p_path = os.path.join(args.meatpy, "meatpy-runs.jsonl")
    p_runs = read_runs(p_path)
    pass1 = None
    if os.path.exists(p_path):
        with open(p_path) as f:
            pass1 = json.loads(next(f, "{}"))
    # PROTOCOL.md section 2: R-b is not run without completeness; a tool that stopped early or
    # read only part of the input is a run that did not complete.
    reasons = []
    if not check["completed"] or check["completeness"] != "met":
        reasons.append("completeness not met, or check did not complete")
    if not dump["completed"]:
        reasons.append("itchbook dump did not complete")
    if not pass1 or pass1.get("message_bytes") != pass1.get("stream_bytes"):
        reasons.append("MeatPy's reader did not read the whole input")
    details = []
    symbols = [compare_symbol(sym, args, m_runs.get(sym), p_runs.get(sym), details, reasons)
               for sym in args.symbols]
    ranking = [c.get("symbol") for c in check.get("ranking", {}).get("compared", [])]
    summary = {"r_b": r_b_status(symbols), "r_a": classify_r_a(check, symbols),
               "symbols_are_the_ranking": ranking == args.symbols,
               "mechanisms": [mid for mid, _, _ in MECHANISMS], "symbols": symbols}
    with open(args.out, "w") as f:
        json.dump(summary, f, indent=1)
        f.write("\n")
    if args.details:
        with open(args.details, "w") as f:
            f.writelines(json.dumps(d) + "\n" for d in details)
    print(json.dumps({"r_b": summary["r_b"], "r_a": summary["r_a"]}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
