# tools

Small host-side helpers used while porting byron. All are Python 3.10+ and have
no third-party dependencies unless noted.

| Script | Purpose |
| --- | --- |
| `fdt2dts.py` | Minimal FDT (.dtb) to DTS-like text. Not a full `dtc`; enough to read a phone's live tree. |
| `extract_node.py` | Print one brace-balanced node from the DTS-like text. |
| `dtbo_extract.py` | Extract the DTBs from an Android DTBO image (`0xd7b7ab1e`). |
| `check_reserved_ranges.py` | Compare a UEFI `MemoryMapLib.c` reserved map with an FDT's `reserved-memory`. |
| `make_byron_uefi.py` | Local-only: copy a myron (SM8850) UEFI package and rename/replace its identity with byron. |

## Android boot image unwrapping

`unpack_bootimg.py` from AOSP is useful for `boot.img` / `vendor_boot.img` /
`init_boot.img`. It is intentionally not committed (`tools/aosp/` is ignored);
fetch it locally:

```sh
mkdir -p tools/aosp
curl -fsSL 'https://android.googlesource.com/platform/system/tools/mkbootimg/+/refs/heads/main/unpack_bootimg.py?format=TEXT' \
  | base64 -d > tools/aosp/unpack_bootimg.py
```

## Private inputs

`make_byron_uefi.py` reads `upstream/myron-uefi` and
`device-dump/byron_live.dtb`; both are gitignored. The result
`upstream/byron-uefi` is also ignored because it embeds the phone's DTB. The
reviewable source of the package is `device/uefi/byron/`.
