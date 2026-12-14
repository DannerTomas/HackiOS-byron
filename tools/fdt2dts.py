#!/usr/bin/env python3
"""Minimal FDT (dtb) to DTS-like text converter.

No external dependencies. Not a full dtc replacement: it prints strings as
strings when the bytes look like one, 32-bit cells otherwise, and raw bytes
for everything else. Enough to read a phone's live device tree.
"""
import struct
import sys

FDT_BEGIN_NODE = 1
FDT_END_NODE = 2
FDT_PROP = 3
FDT_NOP = 4
FDT_END = 9


def align4(n):
    return (n + 3) & ~3


def cstr(buf, off):
    end = buf.index(b"\x00", off)
    return buf[off:end].decode("utf-8", "replace"), end + 1


def is_string_value(v):
    if not v or v[-1] != 0:
        return False
    try:
        s = v[:-1].decode("utf-8")
    except UnicodeDecodeError:
        return False
    parts = v[:-1].split(b"\x00")
    if any(p == b"" for p in parts):
        return False
    return all(32 <= ord(c) < 127 or c in "\t\n\r" for c in s)


def fmt_prop(name, v):
    if is_string_value(v):
        parts = v[:-1].split(b"\x00")
        if len(parts) == 1:
            return '"%s"' % parts[0].decode("utf-8", "replace")
        return ", ".join('"%s"' % p.decode("utf-8", "replace") for p in parts)
    if len(v) % 4 == 0 and len(v) > 0:
        cells = struct.unpack(">%dI" % (len(v) // 4), v)
        if all(c <= 0xFFFFFFFF for c in cells):
            return "<%s>" % " ".join("0x%x" % c for c in cells)
    return "[%s]" % " ".join("%02x" % b for b in v)


def parse(path):
    data = open(path, "rb").read()
    magic, totalsize, off_struct, off_strings, off_rsv, version, lastcomp, bootcpu, size_strings, size_struct = struct.unpack(
        ">10I", data[:40]
    )
    if magic != 0xD00DFEED:
        raise SystemExit("not an FDT: magic=%08x" % magic)
    strings = data[off_strings:off_strings + size_strings]
    struct_block = data[off_struct:off_struct + size_struct]

    out = []
    depth = 0
    pos = 0
    path_stack = []
    while pos < len(struct_block):
        tok, = struct.unpack(">I", struct_block[pos:pos + 4])
        pos += 4
        if tok == FDT_BEGIN_NODE:
            name, pos = cstr(struct_block, pos)
            pos = align4(pos)
            if depth == 0:
                name = "/"
            out.append("    " * depth + name + " {")
            path_stack.append(name)
            depth += 1
        elif tok == FDT_END_NODE:
            depth -= 1
            out.append("    " * depth + "};")
            if path_stack:
                path_stack.pop()
        elif tok == FDT_PROP:
            length, nameoff = struct.unpack(">II", struct_block[pos:pos + 8])
            pos += 8
            pname, _ = cstr(strings, nameoff)
            val = struct_block[pos:pos + length]
            pos += align4(length)
            out.append("    " * depth + "%s = %s;" % (pname, fmt_prop(pname, val)))
        elif tok == FDT_NOP:
            continue
        elif tok == FDT_END:
            break
        else:
            raise SystemExit("bad token %d at %d" % (tok, pos))
    out.append("")
    return "\n".join(out)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: fdt2dts.py in.dtb out.dts")
    text = parse(sys.argv[1])
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote", sys.argv[2], len(text), "chars")
