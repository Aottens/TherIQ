#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Summarise an EMS bus log written by ems_syslog_capture.py (TQ-10).

Usage: python3 tools/ems_log_stats.py docs/ketels/logs/<file>.log.gz

Prints two tables:
  1. every (sender, receiver, type, offset) seen: count, median and p90
     interval, telegram length(s);
  2. for every read request (receiver >= 0x80, as sent by EMS-ESP): the time
     until the answer, per answering device, and the requests nobody answered.

Time base is the EMS-ESP uptime field, not the Mac clock (see
docs/ketels/logs/README.md). Type ids follow EMS-ESP: an EMS+ type with type
bytes 01 A5 is 0x02A5. No CRC check here: EMS-ESP only logs telegrams whose
CRC was good.
"""

import collections
import gzip
import re
import statistics
import sys

LINE = re.compile(r"(\d{3})\+(\d\d):(\d\d):(\d\d\.\d{3}) N \d+: Rx: ([0-9A-F ]+)$")
ANSWER_WINDOW_S = 2.0  # an answer later than this counts as no answer


def parse(path):
    """Yields (uptime_s, bytes) for every Rx line."""
    with gzip.open(path, "rt") if path.endswith(".gz") else open(path) as f:
        for line in f:
            m = LINE.search(line.rstrip())
            if m:
                d, h, mi, s, hexs = m.groups()
                t = int(d) * 86400 + int(h) * 3600 + int(mi) * 60 + float(s)
                yield t, [int(x, 16) for x in hexs.split()]


def key(b):
    """(src, dest without read bit, read?, type, offset) of one telegram."""
    src, dest, read = b[0], b[1] & 0x7F, bool(b[1] & 0x80)
    if b[2] != 0xFF:
        typ = b[2]
    elif read:  # EMS+ read: src dest FF offset length typeH typeL CRC
        typ = ((b[5] << 8) | b[6]) + 0x100
    else:  # EMS+ write/broadcast: src dest FF offset typeH typeL data CRC
        typ = ((b[4] << 8) | b[5]) + 0x100
    return src, dest, read, typ, b[3]


def pct(values, q):
    values = sorted(values)
    return values[min(len(values) - 1, int(q * len(values)))]


def main(path):
    seen = collections.defaultdict(list)
    lengths = collections.defaultdict(set)
    open_reads = []  # (t, src, dest, typ, offset) waiting for an answer
    answers = collections.defaultdict(list)  # responder -> [seconds]
    unanswered = collections.Counter()

    for t, b in parse(path):
        src, dest, read, typ, off = key(b)
        k = (src, dest | (0x80 if read else 0), typ, off)
        seen[k].append(t)
        lengths[k].add(len(b))
        # Drop reads that waited too long: those were not answered.
        while open_reads and t - open_reads[0][0] > ANSWER_WINDOW_S:
            r = open_reads.pop(0)
            unanswered[(r[2], r[3], r[4])] += 1
        if read:
            open_reads.append((t, src, dest, typ, off))
            continue
        for i, r in enumerate(open_reads):
            if (r[2], r[1], r[3], r[4]) == (src, dest, typ, off):
                answers[src].append(t - r[0])
                del open_reads[i]
                break
    for r in open_reads:
        unanswered[(r[2], r[3], r[4])] += 1

    print("src  dest type   off      n   median s    p90 s  length")
    for k in sorted(seen):
        ts = seen[k]
        iv = [b - a for a, b in zip(ts, ts[1:])]
        med = f"{statistics.median(iv):9.1f}" if iv else "        -"
        p90 = f"{pct(iv, 0.9):8.1f}" if iv else "       -"
        typ = f"0x{k[2]:04X}" if k[2] > 0xFF else f"0x{k[2]:02X}  "
        lens = ",".join(str(x) for x in sorted(lengths[k]))
        print(f"0x{k[0]:02X} 0x{k[1]:02X} {typ} 0x{k[3]:02X} {len(ts):6} {med} {p90}  {lens}")

    if answers or unanswered:
        print("\nanswers to read requests (s, from the request echo to the answer)")
        for dev, a in sorted(answers.items()):
            print(f"0x{dev:02X}: n={len(a)} min={min(a):.3f} median={statistics.median(a):.3f} "
                  f"p90={pct(a, 0.9):.3f} max={max(a):.3f}")
        for (dev, typ, off), n in sorted(unanswered.items()):
            print(f"no answer from 0x{dev:02X} to type 0x{typ:02X} offset 0x{off:02X}: {n}x")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
