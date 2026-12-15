#!/usr/bin/env python3
"""
Deterministic binary patcher for Xiaomi 17 Max (byron, SM8850) vendor UEFI DXEs
in Mu-Silicium-hakios.

Patches applied (all verified against stock byron XBL DXEs and SM8850 reference):
  1. UFSDxe.efi -> UFSDxe.patched.efi
     - Exit UFS UniPro HIBERN8 before DME_PEER_GET(0x0002) via .extra trampoline
     - Force ufs_utp_hibern8_control to ignore stale software state (always exit
       hibern8 on enter=0, never re-enter on enter=1)
     - Wake UFS device (W-LU 0xD0) from ABL Sleep mode with START STOP UNIT (ACTIVE)
  2. TzDxeLA.efi -> TzDxeLA.patched.efi
     - Set LoadSecureAppsDone (.data RVA 0xf5f0) = 1 so QseeComDxe skips reloading
       Commonlib/Keymaster on second boot (prevents ASSERT_EFI_ERROR in QseeComDxe.c)
  3. UsbConfigDxe.efi -> UsbConfigDxe.patched.efi
     - Skip HAL_IOMMU "USB0" detach branch at 0x4cec during teardown/handoff
  4. ButtonsDxe.efi -> ButtonsDxe.patched.efi
     - Map power/home scan code 0x102 -> Enter (0x0d) for UEFI Boot Manager menu

Never modifies original .efi files; writes .patched.efi and updates the local .inf
in the Mu-Silicium-hakios Binaries/byron tree.
"""

import argparse
import os
import struct
import sys
from pathlib import Path


def arm64_b(src: int, dst: int) -> int:
    diff = dst - src
    if diff % 4 != 0:
        raise ValueError(f"Unaligned branch {hex(src)} -> {hex(dst)}")
    imm26 = (diff >> 2)
    if not (-(1 << 25) <= imm26 < (1 << 25)):
        raise ValueError(f"Branch out of range {hex(src)} -> {hex(dst)}")
    return 0x14000000 | (imm26 & 0x03FFFFFF)


def arm64_bl(src: int, dst: int) -> int:
    diff = dst - src
    if diff % 4 != 0:
        raise ValueError(f"Unaligned bl {hex(src)} -> {hex(dst)}")
    imm26 = (diff >> 2)
    if not (-(1 << 25) <= imm26 < (1 << 25)):
        raise ValueError(f"BL out of range {hex(src)} -> {hex(dst)}")
    return 0x94000000 | (imm26 & 0x03FFFFFF)


def arm64_cbnz_w(reg: int, src: int, dst: int) -> int:
    diff = dst - src
    if diff % 4 != 0:
        raise ValueError(f"Unaligned cbnz {hex(src)} -> {hex(dst)}")
    imm19 = (diff >> 2)
    if not (-(1 << 18) <= imm19 < (1 << 18)):
        raise ValueError(f"CBNZ out of range {hex(src)} -> {hex(dst)}")
    return 0x35000000 | ((imm19 & 0x7FFFF) << 5) | (reg & 0x1F)


def parse_pe(data: bytearray):
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_off : pe_off + 4] != b"PE\x00\x00":
        raise ValueError("Invalid PE signature")
    nsec = struct.unpack_from("<H", data, pe_off + 6)[0]
    opt_sz = struct.unpack_from("<H", data, pe_off + 20)[0]
    opt_off = pe_off + 24
    sec_align, file_align = struct.unpack_from("<II", data, opt_off + 32)
    sz_img, sz_hdr = struct.unpack_from("<II", data, opt_off + 56)
    sec_off = opt_off + opt_sz
    secs = []
    for i in range(nsec):
        o = sec_off + i * 40
        name = bytes(data[o : o + 8]).rstrip(b"\x00").decode("ascii", errors="ignore")
        vs, va, rs, ro, _, _, _, _, ch = struct.unpack_from("<IIIIIIHHI", data, o + 8)
        secs.append(dict(name=name, va=va, vs=vs, ro=ro, rs=rs, ch=ch, hdr_off=o))
    return dict(
        pe_off=pe_off,
        nsec=nsec,
        opt_off=opt_off,
        opt_sz=opt_sz,
        sec_off=sec_off,
        sec_align=sec_align,
        file_align=file_align,
        sz_img=sz_img,
        sz_hdr=sz_hdr,
        secs=secs,
    )


def rva_to_fo(pe: dict, rva: int) -> int:
    for s in pe["secs"]:
        if s["va"] <= rva < s["va"] + s["rs"]:
            return s["ro"] + (rva - s["va"])
    raise ValueError(f"RVA {hex(rva)} not mapped in any PE section")


def patch_u32(data: bytearray, pe: dict, rva: int, expected: int, new_val: int, label: str):
    fo = rva_to_fo(pe, rva)
    actual = struct.unpack_from("<I", data, fo)[0]
    if actual != expected:
        raise ValueError(
            f"{label} @ RVA {hex(rva)} (fo {hex(fo)}): expected {hex(expected)}, got {hex(actual)}"
        )
    struct.pack_into("<I", data, fo, new_val)
    print(f"  [patch] {label} @ {hex(rva)}: {hex(expected)} -> {hex(new_val)}")


def patch_u8(data: bytearray, pe: dict, rva: int, expected: int, new_val: int, label: str):
    fo = rva_to_fo(pe, rva)
    actual = data[fo]
    if actual != expected:
        raise ValueError(
            f"{label} @ RVA {hex(rva)} (fo {hex(fo)}): expected {hex(expected)}, got {hex(actual)}"
        )
    data[fo] = new_val
    print(f"  [patch] {label} @ {hex(rva)}: {hex(expected)} -> {hex(new_val)}")


def update_inf(inf_path: Path, orig_name: str, patched_name: str):
    txt = inf_path.read_text(encoding="utf-8")
    old_line = f"PE32|{orig_name}|*"
    new_line = f"PE32|{patched_name}|*"
    if new_line in txt:
        print(f"  [inf]   {inf_path.name} already points to {patched_name}")
        return
    if old_line not in txt:
        raise ValueError(f"{inf_path}: could not find {old_line!r}")
    inf_path.write_text(txt.replace(old_line, new_line, 1), encoding="utf-8")
    print(f"  [inf]   {inf_path.name}: {orig_name} -> {patched_name}")


def patch_ufsdxe(drv_dir: Path):
    print("==> Patching UFSDxe.efi")
    orig = drv_dir / "UFSDxe.efi"
    out = drv_dir / "UFSDxe.patched.efi"
    data = bytearray(orig.read_bytes())
    pe = parse_pe(data)

    if pe["nsec"] != 3 or pe["sz_img"] != 0x2B000 or len(data) != 0x2B000:
        raise ValueError(
            f"Unexpected UFSDxe PE geometry: nsec={pe['nsec']} sz_img={hex(pe['sz_img'])} len={hex(len(data))}"
        )
    new_hdr_off = pe["sec_off"] + pe["nsec"] * 40
    if new_hdr_off + 40 > pe["sz_hdr"]:
        raise ValueError("No room in PE header for .extra section")
    if any(b != 0 for b in data[new_hdr_off : new_hdr_off + 40]):
        raise ValueError("PE section header slot for .extra is non-zero")

    extra_va = 0x2B000
    extra_sz = 0x1000

    # 1. ufs_open (W-LU 0xD0): replace TEST UNIT READY with START STOP UNIT (ACTIVE=1)
    patch_u32(data, pe, 0xCB80, 0x94000818, 0xD2800021, "ufs_open mov x1, #1")
    patch_u32(data, pe, 0xCB84, 0x35FFFD80, arm64_bl(0xCB84, 0xED00), "ufs_open bl start_stop_unit")

    # 2. ufs_utp_hibern8_control: ignore stale software flag [x0, #0x4b1]
    patch_u32(data, pe, 0x13F40, 0x3952C408, 0x2A1F03E8, "hibern8_control mov w8, wzr")

    # 3. ufs_utp_init: redirect DME_PEER_GET call at 0x15210 to .extra trampoline
    patch_u32(data, pe, 0x15210, 0x97FFFE5F, arm64_b(0x15210, extra_va), "ufs_utp_init b .extra")

    # 4. Append .extra executable section at 0x2b000
    trampoline = [
        0x2A1F03E1,                            # 2b000: mov  w1, wzr (enter=0 -> exit hibern8)
        arm64_bl(extra_va + 0x04, 0x13F2C),    # 2b004: bl   ufs_utp_hibern8_control
        arm64_cbnz_w(0, extra_va + 0x08, extra_va + 0x18),  # 2b008: cbnz w0, err
        0xAA1303E0,                            # 2b00c: mov  x0, x19
        arm64_bl(extra_va + 0x10, 0x14B8C),    # 2b010: bl   DME_PEER_GET(0x0002)
        arm64_b(extra_va + 0x14, 0x15214),     # 2b014: b    0x15214 (resume normal check)
        0x2A0003FA,                            # 2b018: mov  w26, w0 (err: preserve status)
        0x52801341,                            # 2b01c: mov  w1, #0x9a (distinct hibern8-exit log tag)
        0xAA1303E0,                            # 2b020: mov  x0, x19
        arm64_b(extra_va + 0x24, 0x14DDC),     # 2b024: b    ufs_utp_init error epilogue
    ]
    extra_buf = bytearray(extra_sz)
    for idx, insn in enumerate(trampoline):
        struct.pack_into("<I", extra_buf, idx * 4, insn)

    # Update PE headers: NumberOfSections 3->4, SizeOfImage 0x2b000->0x2c000, add .extra header
    struct.pack_into("<H", data, pe["pe_off"] + 6, pe["nsec"] + 1)
    struct.pack_into("<I", data, pe["opt_off"] + 56, extra_va + extra_sz)
    struct.pack_into(
        "<8sIIIIIIHHI",
        data,
        new_hdr_off,
        b".extra\x00\x00",
        extra_sz,
        extra_va,
        extra_sz,
        extra_va,
        0,
        0,
        0,
        0,
        0x60000020,  # IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ
    )
    data.extend(extra_buf)
    out.write_bytes(data)
    print(f"  [write] {out} ({len(data)} bytes)")
    update_inf(drv_dir / "UFSDxe.inf", "UFSDxe.efi", "UFSDxe.patched.efi")


def patch_tzdxela(drv_dir: Path):
    print("==> Patching TzDxeLA.efi")
    orig = drv_dir / "TzDxeLA.efi"
    out = drv_dir / "TzDxeLA.patched.efi"
    data = bytearray(orig.read_bytes())
    pe = parse_pe(data)

    # Sanity-check the two ldrb w8, [x22, #0x5f0] call sites in QseeComDxe
    for check_rva in (0x3078, 0x33C8):
        fo = rva_to_fo(pe, check_rva)
        insn = struct.unpack_from("<I", data, fo)[0]
        if insn != 0x3957C2C8:
            raise ValueError(f"TzDxeLA guard check failed @ {hex(check_rva)}: {hex(insn)}")

    patch_u8(data, pe, 0xF5F0, 0x00, 0x01, "LoadSecureAppsDone = 1")
    out.write_bytes(data)
    print(f"  [write] {out} ({len(data)} bytes)")
    update_inf(drv_dir / "TzDxeLA.inf", "TzDxeLA.efi", "TzDxeLA.patched.efi")


def patch_usbconfigdxe(drv_dir: Path):
    print("==> Patching UsbConfigDxe.efi")
    orig = drv_dir / "UsbConfigDxe.efi"
    out = drv_dir / "UsbConfigDxe.patched.efi"
    data = bytearray(orig.read_bytes())
    pe = parse_pe(data)

    patch_u32(data, pe, 0x4CEC, 0x34000128, arm64_b(0x4CEC, 0x4D10), "UsbConfigDxe skip USB0 detach")
    out.write_bytes(data)
    print(f"  [write] {out} ({len(data)} bytes)")
    update_inf(drv_dir / "UsbConfigDxe.inf", "UsbConfigDxe.efi", "UsbConfigDxe.patched.efi")


def patch_buttonsdxe(drv_dir: Path):
    print("==> Patching ButtonsDxe.efi")
    orig = drv_dir / "ButtonsDxe.efi"
    out = drv_dir / "ButtonsDxe.patched.efi"
    data = bytearray(orig.read_bytes())
    pe = parse_pe(data)

    patch_u32(data, pe, 0x3810, 0x52802048, 0x528001A8, "ButtonsDxe mov w8, #0xd")
    patch_u32(data, pe, 0x3814, 0x17FFFFE8, arm64_b(0x3814, 0x383C), "ButtonsDxe b 0x383c")
    out.write_bytes(data)
    print(f"  [write] {out} ({len(data)} bytes)")
    update_inf(drv_dir / "ButtonsDxe.inf", "ButtonsDxe.efi", "ButtonsDxe.patched.efi")


def main() -> int:
    ap = argparse.ArgumentParser(description="Patch byron SM8850 vendor UEFI DXEs")
    ap.add_argument(
        "--binaries-dir",
        default="/root/work/Mu-Silicium-hakios/Binaries/byron",
        help="Path to Mu-Silicium-hakios Binaries/byron directory",
    )
    args = ap.parse_args()
    root = Path(args.binaries_dir)
    if not root.is_dir():
        print(f"ERROR: binaries dir not found: {root}", file=sys.stderr)
        return 1

    patch_ufsdxe(root / "UFSDxe")
    patch_tzdxela(root / "TzDxeLA")
    patch_usbconfigdxe(root / "UsbConfigDxe")
    patch_buttonsdxe(root / "ButtonsDxe")
    print("ALL 4 BYRON VENDOR DXEs PATCHED AND VERIFIED.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
