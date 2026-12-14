#!/usr/bin/env python3
"""Compare a UEFI MemoryMapLib reserved map with a live FDT's reserved-memory.

Reads the DTS-like output of tools/fdt2dts.py (4-space indentation) and the
MemoryMapLib.c table. Reports reserved ranges in the FDT that no MEM_RES entry
covers.
"""
import re
import sys

dts_path, map_path = sys.argv[1], sys.argv[2]

lines = open(dts_path, encoding="utf-8").read().splitlines()
ranges = []
inside = False
child = None
for line in lines:
    if re.match(r"^ {4}reserved-memory\s*\{", line):
        inside = True
        continue
    if not inside:
        continue
    if re.match(r"^ {4}\};", line):
        break
    m = re.match(r"^ {8}([A-Za-z0-9_,.@+:\\-]+)\s*\{", line)
    if m:
        child = m.group(1)
        continue
    if re.match(r"^ {8}\};", line):
        child = None
        continue
    if child and re.match(r"^ {12}reg = <", line):
        cells = re.findall(r"0x[0-9a-fA-F]+|\d+", line)
        nums = [int(c, 0) for c in cells]
        for i in range(0, len(nums) - 3, 4):
            base = (nums[i] << 32) | nums[i + 1]
            size = (nums[i + 2] << 32) | nums[i + 3]
            ranges.append((child, base, size))

map_entries = []
text = open(map_path, encoding="utf-8").read()
entry = re.compile(r'\{"(?P<name>[^"]+)",\s*(?P<base>0x[0-9A-Fa-f]+),\s*(?P<size>0x[0-9A-Fa-f]+),\s*(?P<hob>\w+),\s*(?P<res>\w+),')
for m in entry.finditer(text):
    if m.group("res") == "MEM_RES":
        map_entries.append((m.group("name").strip(), int(m.group("base"), 16), int(m.group("size"), 16)))

print("FDT reserved ranges:", len(ranges))
print("map MEM_RES entries:", len(map_entries))
faults = 0
for name, base, size in ranges:
    if size == 0:
        continue
    covered = any(base >= mbase and base + size <= mbase + msize for _, mbase, msize in map_entries)
    if not covered:
        print("UNCOVERED  %-32s %#x + %#x" % (name, base, size))
        faults += 1
print("faults:", faults)
