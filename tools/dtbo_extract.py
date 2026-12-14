#!/usr/bin/env python3
"""Extract DTBs from an Android DTBO image (magic 0xd7b7ab1e)."""
import os
import struct
import sys

path, outdir = sys.argv[1], sys.argv[2]
data = open(path, "rb").read()
(magic, total_size, header_size, entry_size, entry_count,
 entry_offset, page_size, version) = struct.unpack_from(">8I", data, 0)
if magic != 0xD7B7AB1E:
    raise SystemExit("not a DTBO image: %08x" % magic)
print("total=%d header=%d entry_size=%d entries=%d entry_off=%d page=%d version=%d" % (
    total_size, header_size, entry_size, entry_count, entry_offset, page_size, version))
os.makedirs(outdir, exist_ok=True)
for i in range(entry_count):
    off = entry_offset + i * entry_size
    dtb_size, dtb_offset, dtb_id, dtb_rev = struct.unpack_from(">4I", data, off)
    custom = struct.unpack_from(">4I", data, off + 16)
    out = os.path.join(outdir, "dtbo_%02d_id%08x_rev%08x.dtb" % (i, dtb_id, dtb_rev))
    if dtb_offset + dtb_size > len(data):
        print("skip %d: out of range offset=%d size=%d" % (i, dtb_offset, dtb_size))
        continue
    open(out, "wb").write(data[dtb_offset:dtb_offset + dtb_size])
    print("%s size=%d id=%08x rev=%08x custom=%s" % (out, dtb_size, dtb_id, dtb_rev, custom))
