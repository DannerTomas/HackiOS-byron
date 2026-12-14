#!/usr/bin/env python3
"""Pack and verify a Xiaomi 17 Max (byron) Android boot image for `fastboot boot`.

Layout:
  kernel  = gzip(BootShim + SILICIUM_UEFI.fd + [XNUP payload]) + byron.dtb
  output  = Android boot image v0 (page_size=2048, 5-byte dummy ramdisk, SHA-1 ID)

Unlike stock Mu-Silicium packaging, this script:
  1. Appends the optional XNUP payload (containing HakiOS loader.efi) right after
     SILICIUM_UEFI.fd so BootShim copies it to PAYLOAD_BASE (0xF0000000).
  2. Updates the ARM64 Linux Image header `image_size` field (offset 16) to cover
     the full BootShim + FD + payload blob (16-byte aligned) so ABL never truncates
     or places the DTB over the appended XNUP payload.
  3. Verifies the generated boot image end-to-end (Android header, SHA-1 digest,
     gzip decompression, ARM64 Image header, FD alignment, XNUP/loader.efi magic,
     and trailing FDT magic).
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import struct
import sys
import zlib
from pathlib import Path

BASE = 0x10000000
KERNEL_OFFSET = 0x00008000
RAMDISK_OFFSET = 0x01000000
TAGS_OFFSET = 0x00000100
PAGE_SIZE = 2048
RAMDISK = b"dummy"

FD_SIZE_EXPECTED = 0x300000
PAYLOAD_MAX_SIZE = 0x03800000
FDT_MAGIC = b"\xd0\x0d\xfe\xed"
XNUP_MAGIC = b"XNUP"


def pad_to(data: bytes, align: int) -> bytes:
    rem = len(data) % align
    return data if rem == 0 else data + b"\x00" * (align - rem)


def build_boot_img_v0(kernel: bytes) -> bytes:
    sha = hashlib.sha1()
    for part in (kernel, RAMDISK, b""):
        sha.update(part)
        sha.update(struct.pack("<I", len(part)))
    header = struct.pack(
        "<8s10I16s512s32s1024s",
        b"ANDROID!",
        len(kernel),
        BASE + KERNEL_OFFSET,
        len(RAMDISK),
        BASE + RAMDISK_OFFSET,
        0,
        0,
        BASE + TAGS_OFFSET,
        PAGE_SIZE,
        0,  # header_version = 0 (proven accepted by byron SM8850 ABL)
        0,  # os_version
        b"",
        b"",
        sha.digest(),
        b"",
    )
    return pad_to(header, PAGE_SIZE) + pad_to(kernel, PAGE_SIZE) + pad_to(RAMDISK, PAGE_SIZE)


def pack(shim: bytes, fd: bytes, dtb: bytes, payload: bytes) -> bytes:
    if len(shim) < 64 or shim[56:60] != b"ARMd":
        raise SystemExit("pack_byron_boot: shim is missing ARM64 Image magic 'ARMd' at offset 56")
    if len(shim) % 16 != 0:
        raise SystemExit(f"pack_byron_boot: shim length {len(shim):#x} is not 16-byte aligned")
    if len(fd) != FD_SIZE_EXPECTED:
        raise SystemExit(f"pack_byron_boot: FD size {len(fd):#x} != expected {FD_SIZE_EXPECTED:#x}")
    if dtb[:4] != FDT_MAGIC:
        raise SystemExit("pack_byron_boot: DTB is missing FDT magic 0xd00dfeed")
    if payload:
        if len(payload) < 8 or payload[:4] != XNUP_MAGIC:
            raise SystemExit("pack_byron_boot: payload is not a valid XNUP container")
        if len(payload) > PAYLOAD_MAX_SIZE - 0x1000:
            raise SystemExit(f"pack_byron_boot: payload {len(payload):#x} exceeds XNU_Payload reservation")

    blob = bytearray(pad_to(shim + fd + payload, 16))
    # Update ARM64 Image header image_size (offset 16) to cover shim + fd + payload.
    struct.pack_into("<Q", blob, 16, len(blob))

    kernel_gz = gzip.compress(bytes(blob), compresslevel=9, mtime=0)
    return build_boot_img_v0(kernel_gz + dtb)


def verify(img: bytes, expect_payload: bool) -> dict[str, int | str]:
    magic, ksize, _, rsize, _, ssize, _, _, page, ver = struct.unpack_from("<8s9I", img, 0)
    assert magic == b"ANDROID!", f"bad boot magic {magic!r}"
    assert page == PAGE_SIZE, f"unexpected page size {page}"
    assert ver == 0, f"unexpected header version {ver}"
    assert rsize == len(RAMDISK), f"unexpected ramdisk size {rsize}"
    assert ssize == 0, f"unexpected second size {ssize}"
    assert len(img) % PAGE_SIZE == 0, "boot image not page-aligned"

    kernel = img[page : page + ksize]
    ramdisk_off = page + ((ksize + page - 1) // page) * page
    ramdisk = img[ramdisk_off : ramdisk_off + rsize]
    assert ramdisk == RAMDISK, "ramdisk mismatch"

    sha = hashlib.sha1()
    for part in (kernel, ramdisk, b""):
        sha.update(part)
        sha.update(struct.pack("<I", len(part)))
    assert img[576:596] == sha.digest(), "Android boot image SHA-1 ID mismatch"

    decomp = zlib.decompressobj(31)
    raw = decomp.decompress(kernel)
    dtb = decomp.unused_data
    assert dtb[:4] == FDT_MAGIC, "trailing DTB missing FDT magic"
    assert len(raw) % 16 == 0, f"decompressed blob {len(raw):#x} not 16-byte aligned"
    assert raw[56:60] == b"ARMd", "missing ARM64 Image magic in decompressed blob"

    text_off, image_size, flags = struct.unpack_from("<QQQ", raw, 8)
    assert image_size == len(raw), f"ARM64 image_size {image_size:#x} != raw len {len(raw):#x}"

    # Locate XNUP payload if expected (FD is 0x300000 bytes immediately after BootShim).
    # BootShim ends right where FVMAIN_COMPACT starts (zero-vector + _FVH at +0x28).
    fv_idx = raw.find(b"_FVH")
    assert fv_idx > 0x28, "UEFI FV header '_FVH' not found in decompressed blob"
    fd_off = fv_idx - 0x28
    assert fd_off % 16 == 0, f"FD offset {fd_off:#x} not 16-byte aligned"
    payload_off = fd_off + FD_SIZE_EXPECTED

    info: dict[str, int | str] = {
        "img_size": len(img),
        "kernel_gz_dtb_size": ksize,
        "dtb_size": len(dtb),
        "raw_size": len(raw),
        "shim_size": fd_off,
        "text_offset": text_off,
        "image_size": image_size,
        "flags": flags,
        "payload_size": 0,
    }
    if expect_payload:
        assert raw[payload_off : payload_off + 4] == XNUP_MAGIC, (
            f"missing XNUP magic at {payload_off:#x}: got {raw[payload_off:payload_off+4]!r}"
        )
        psize = struct.unpack_from("<I", raw, payload_off + 4)[0]
        assert payload_off + 8 + psize <= len(raw), "truncated XNUP payload"
        # Verify loader.efi entry exists inside XNUP
        cur = payload_off + 8
        end = cur + psize
        found_loader = False
        while cur + 24 <= end:
            name = raw[cur : cur + 16].split(b"\x00", 1)[0].decode("ascii", "replace")
            if not name:
                break
            esz = struct.unpack_from("<I", raw, cur + 16)[0]
            if name == "loader.efi":
                assert raw[cur + 24 : cur + 26] == b"MZ", "loader.efi missing MZ header"
                found_loader = True
                info["loader_size"] = esz
            cur += 24 + ((esz + 15) & ~15)
        assert found_loader, "XNUP payload does not contain loader.efi"
        info["payload_size"] = psize + 8
    return info


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack and verify a byron fastboot-bootable UEFI image.")
    ap.add_argument("--shim", type=Path, required=True, help="Path to BootShim-screen.bin or BootShim.bin")
    ap.add_argument("--fd", type=Path, required=True, help="Path to SILICIUM_UEFI.fd")
    ap.add_argument("--dtb", type=Path, required=True, help="Path to byron.dtb")
    ap.add_argument("--payload", type=Path, help="Optional XNUP payload (e.g. byron-usb.payload)")
    ap.add_argument("-o", "--output", type=Path, required=True, help="Output Android boot image path")
    args = ap.parse_args()

    shim = args.shim.read_bytes()
    fd = args.fd.read_bytes()
    dtb = args.dtb.read_bytes()
    payload = args.payload.read_bytes() if args.payload else b""

    img = pack(shim, fd, dtb, payload)
    info = verify(img, expect_payload=bool(payload))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(img)

    print(
        f"OK {args.output}: {info['img_size']} B | shim={info['shim_size']:#x} "
        f"fd={FD_SIZE_EXPECTED:#x} payload={info['payload_size']:#x} "
        f"raw={info['raw_size']:#x} image_size={info['image_size']:#x} "
        f"dtb={info['dtb_size']} B"
        + (f" loader.efi={info['loader_size']} B" if "loader_size" in info else "")
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
