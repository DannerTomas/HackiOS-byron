#!/usr/bin/env python3
"""Extract a node block (brace-balanced) from a DTS-like file by name substring."""
import sys

path, needle = sys.argv[1], sys.argv[2]
lines = open(path, encoding="utf-8").read().splitlines()
starts = [i for i, l in enumerate(lines) if needle in l and l.rstrip().endswith("{")]
if not starts:
    raise SystemExit("not found: " + needle)
for start in starts:
    depth = 0
    out = []
    for i in range(start, len(lines)):
        line = lines[i]
        out.append(line)
        depth += line.count("{") - line.count("}")
        if depth <= 0 and i > start:
            break
    print("\n".join(out))
    print("\n" + "=" * 80 + "\n")
