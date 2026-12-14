#!/usr/bin/env python3
"""Extract pinned SM8850 DXE inputs outside Git from public byron firmware."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import struct
import urllib.request
import zlib
from uuid import UUID

from uefi_firmware.uefi import FirmwareFile, FirmwareVolume

ROOT = Path(__file__).resolve().parent
URL = (
    "https://github.com/XiaomiFirmwareUpdaterReleases/firmware_xiaomi_byron/"
    "releases/download/stable-01.12.2026/"
    "fw_byron_byron-ota_full-OS4.0.5.0.XAFCNXM-user-17.0-f216b9cab2.zip"
)
IMAGE_SHA256 = "e5fa7b58df9e0e6119018a3bcc0df7b60bf60175716731b66ce37daf9ca42529"
EXPECTED_SEGMENT = (0xC6800000, 0xC6800000, 0x2A8000, 0x2A8000)


def _fetch_range(url: str, start: int, end: int) -> bytes:
    req = urllib.request.Request(url, headers={"Range": f"bytes={start}-{end}"})
    with urllib.request.urlopen(req, timeout=60) as resp:
        return resp.read()


def fetch_uefi_from_zip_url(url: str) -> bytes:
    """Fetch only firmware-update/uefi.img from a remote ZIP via HTTP Range."""
    req = urllib.request.Request(url, method="HEAD")
    with urllib.request.urlopen(req, timeout=20) as resp:
        total = int(resp.headers["Content-Length"])

    tail = _fetch_range(url, max(0, total - 65536), total - 1)
    eocd = tail.rfind(b"PK\x05\x06")
    if eocd < 0:
        raise ValueError("ZIP end-of-central-directory record not found")
    cd_size, cd_off = struct.unpack_from("<II", tail, eocd + 12)
    cd = _fetch_range(url, cd_off, cd_off + cd_size - 1)

    pos = 0
    while pos < len(cd):
        if cd[pos : pos + 4] != b"PK\x01\x02":
            raise ValueError("Corrupt ZIP central directory")
        method = struct.unpack_from("<H", cd, pos + 10)[0]
        comp_sz = struct.unpack_from("<I", cd, pos + 20)[0]
        uncomp_sz = struct.unpack_from("<I", cd, pos + 24)[0]
        nlen, elen, clen = struct.unpack_from("<HHH", cd, pos + 28)
        lhoff = struct.unpack_from("<I", cd, pos + 42)[0]
        name = cd[pos + 46 : pos + 46 + nlen].decode("utf-8", errors="replace")
        if name == "firmware-update/uefi.img":
            lf = _fetch_range(url, lhoff, lhoff + 255)
            if lf[:4] != b"PK\x03\x04":
                raise ValueError("Corrupt ZIP local file header")
            ln, le = struct.unpack_from("<HH", lf, 26)
            data_start = lhoff + 30 + ln + le
            raw = _fetch_range(url, data_start, data_start + comp_sz - 1)
            data = zlib.decompress(raw, -15) if method == 8 else raw
            if len(data) != uncomp_sz:
                raise ValueError("Extracted uefi.img size mismatch")
            return data
        pos += 46 + nlen + elen + clen

    raise ValueError("firmware-update/uefi.img not found in archive")


def extract(data: bytes, output: Path) -> None:
    if hashlib.sha256(data).hexdigest() != IMAGE_SHA256:
        raise ValueError("byron uefi.img SHA-256 mismatch")
    if data[:4] != b"\x7fELF" or data[4:6] != b"\x02\x01":
        raise ValueError("expected a little-endian ELF64 UEFI image")

    phoff, = struct.unpack_from("<Q", data, 32)
    stride, count = struct.unpack_from("<HH", data, 54)
    segments = [struct.unpack_from("<IIQQQQQQ", data, phoff + i * stride) for i in range(count)]
    segment, = [p for p in segments if p[0] == 1]
    if segment[3:7] != EXPECTED_SEGMENT:
        raise ValueError("stock UEFI mapping no longer matches the byron handoff")

    fv = FirmwareVolume(data[segment[2] : segment[2] + segment[5]])
    if not fv.valid_header or not fv.process():
        raise ValueError("cannot parse the pinned byron firmware volume")

    expected = json.loads((ROOT / "Resources/vendor-inputs.json").read_text(encoding="utf-8"))
    found = {}

    def walk(obj):
        if obj is None:
            return
        if isinstance(obj, FirmwareFile):
            names = [s.name for s in obj.sections if s.type == 0x15]
            if names and names[0] in expected:
                name, = names
                if not re.fullmatch(r"[A-Za-z0-9_.+-]+", name):
                    raise ValueError("invalid firmware input name: " + name)
                images = [s.data for s in obj.sections if s.type == 0x10]
                raw = [s.data for s in obj.sections if s.type == 0x19]
                payload, = images or raw
                info = expected[name]
                actual = (len(payload), hashlib.sha256(payload).hexdigest(), str(UUID(bytes_le=obj.guid)))
                if actual != (info["size"], info["sha256"], info["guid"]):
                    raise ValueError("vendor input mismatch: " + name)
                if name in found:
                    raise ValueError("duplicate vendor input: " + name)
                found[name] = True

                if images:
                    pe, = struct.unpack_from("<I", payload, 0x3C)
                    if (
                        payload[:2] != b"MZ"
                        or payload[pe : pe + 4] != b"PE\0\0"
                        or struct.unpack_from("<H", payload, pe + 4)[0] != 0xAA64
                    ):
                        raise ValueError("not an AARCH64 PE image: " + name)
                    directory = output / name
                    directory.mkdir(parents=True, exist_ok=True)
                    (directory / f"{name}.efi").write_bytes(payload)
                    deps = [s.data for s in obj.sections if s.type == 0x13]
                    binary = f"  PE32|{name}.efi|*\n"
                    if deps:
                        dep, = deps
                        if hashlib.sha256(dep).hexdigest() != info["depex_sha256"]:
                            raise ValueError("dependency expression mismatch: " + name)
                        (directory / f"{name}.depex").write_bytes(dep)
                        binary += f"  DXE_DEPEX|{name}.depex|*\n"
                    elif info.get("depex_sha256"):
                        raise ValueError("missing dependency expression: " + name)
                    (directory / f"{name}.inf").write_text(
                        "[Defines]\n  INF_VERSION = 0x0001001B\n"
                        f"  BASE_NAME = {name}\n  FILE_GUID = {info['guid']}\n"
                        "  MODULE_TYPE = DXE_DRIVER\n  VERSION_STRING = 1.0\n"
                        "  ENTRY_POINT = EfiEntry\n\n[Binaries.AARCH64]\n" + binary + "\n[Depex]\n  TRUE\n",
                        encoding="utf-8",
                    )
                else:
                    directory = output / "RawFiles"
                    directory.mkdir(parents=True, exist_ok=True)
                    (directory / name).write_bytes(payload)

        for child in getattr(obj, "objects", []):
            walk(child)

    walk(fv)
    if set(found) != set(expected):
        raise ValueError("missing vendor inputs: " + ", ".join(sorted(set(expected) - set(found))))
    print(f"Verified {len(found)} byron vendor inputs -> {output}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mu-root", type=Path, required=True)
    parser.add_argument("--image", type=Path, help="Local uefi.img path (otherwise fetched from URL)")
    args = parser.parse_args()

    output = args.mu_root / "Binaries/byron"
    if args.image:
        data = args.image.read_bytes()
    else:
        data = fetch_uefi_from_zip_url(URL)
    extract(data, output)


if __name__ == "__main__":
    main()
