#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the windows of bp_walk in a retire log.

Usage: walk-check.py <retire log> [NODES [WORDS]]

A window is the span between two `mark` lines. Each one must show, inside the
pools (0x8010_0000 to 0x8010_4000), NODES loads of a next pointer, NODES * WORDS
loads of a payload word and NODES * WORDS stores, by default 64 and 6. The
payload words are the addresses that are stored to; a load of any other address
in the pools is a next pointer. Prints the number of windows and their cycles,
and exits with 1 when a window differs.
"""
import re
import sys

POOLS = (0x80100000, 0x80104000)
MEM = re.compile(r"mem=([rw]):([0-9a-f]{8}):")
MARK = re.compile(r"^mark cycle=(\d+)")


def windows(path):
    start = None
    loads, stores = [], []
    with open(path, encoding="utf-8") as f:
        for line in f:
            m = MARK.match(line)
            if m:
                cycle = int(m.group(1))
                if start is None:
                    start, loads, stores = cycle, [], []
                else:
                    yield cycle - start, loads, stores
                    start = None
                continue
            if start is None:
                continue
            m = MEM.search(line)
            if m:
                addr = int(m.group(2), 16)
                if POOLS[0] <= addr < POOLS[1]:
                    (loads if m.group(1) == "r" else stores).append(addr)


def main():
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        return 2
    nodes = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    words = int(sys.argv[3]) if len(sys.argv) > 3 else 6
    cycles, bad = [], 0
    for n, (cyc, loads, stores) in enumerate(windows(sys.argv[1])):
        payload = set(stores)
        nexts = [a for a in loads if a not in payload]
        ok = (
            len(nexts) == nodes
            and len(loads) - len(nexts) == nodes * words
            and len(stores) == nodes * words
        )
        if not ok:
            bad += 1
            print(
                f"window {n}: {len(nexts)} next loads, "
                f"{len(loads) - len(nexts)} payload loads, {len(stores)} stores"
            )
        cycles.append(cyc)
    if not cycles:
        print("no window in the log")
        return 1
    print(
        f"{len(cycles)} windows, {min(cycles)} to {max(cycles)} cycles, "
        f"{bad} with a wrong count of accesses"
    )
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
