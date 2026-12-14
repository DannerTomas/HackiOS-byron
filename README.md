# HakiOS / HackiOS on Xiaomi 17 Max (`byron`)

Porting workspace for bringing **HakiOS / HackiOS** (Apple's XNU kernel plus a
Darwin user space laid out from an IPSW) to the **Xiaomi 17 Max**, codename
`byron`, model `2605EPN8EC` (Qualcomm SM8850 "Canoe", Adreno 840v2).

The work follows the [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel)
porting model and borrows heavily from the SM8850 Xiaomi 17 (`pudding`) and
Redmi K90 Pro Max (`myron`) community ports. The first target is a **RAM-only
UEFI + loader boot** (`fastboot boot`), with no partition writes.

## Status

| Item | State |
| --- | --- |
| Phone identity / hardware inventory | captured; see `docs/hardware-byron.md` |
| HakiOS board package (`board.dts`, `soc.dtsi`) | written; `tools/boards.py check` passes |
| Mu-Silicium UEFI package for byron | written; memory map validated |
| UEFI / loader build | **pending**; needs the Linux/WSL build environment |
| First `fastboot boot` | not attempted |
| Kernel / Darwin user space | not started |

The UEFI memory map was checked against byron's own `reserved-memory`:
**50 reserved ranges, 0 uncovered** (see `docs/hardware-byron.md`).

## Layout

```
.
├── device/
│   ├── hakios/byron/          HakiOS device package: board.dts, soc.dtsi, notes
│   └── uefi/byron/            Mu-Silicium platform package (source only)
├── docs/
│   ├── hardware-byron.md      sanitized hardware notes
│   └── porting-plan.md        build order, first-boot plan, open items
├── scripts/
│   └── check-privacy.py       refuses to commit device-identifying material
├── tools/                     FDT/DTBO parsers, memory-map checker, generators
├── .gitignore                 private dumps, firmware, images, upstream clones
└── README.md
```

`upstream/` (cloned HakiOS / Mu-Silicium bases), `device-dump/` (everything
pulled from the phone) and `notes/` are **local only** and ignored. They are
needed for a build but must never be pushed.

## Privacy rule

This repository intentionally contains **no unit-specific fingerprint**:

- no serial number, IMEI/MEID, Wi-Fi or Bluetooth MAC address;
- no panel cell ID / OLED write-protection data;
- no exact build fingerprint or system identity string;
- no live DTB/DTS, props dump, boot/vendor_boot image, modem/bluetooth image or
  vendor firmware.

Those stay in `device-dump/` and are gitignored. Before committing, run:

```sh
python3 scripts/check-privacy.py
```

It checks the staged file list and the staged contents for private paths, MAC
addresses and the usual serial/identity property names. Install the tracked
pre-commit hook once per clone:

```sh
sh scripts/install-hooks.sh
```

The hook runs the same check on every commit.

## Build plan

1. Enable WSL2 + Ubuntu 24.04 (this machine has the Windows features enabled;
   a reboot is pending).
2. Install clang 19+/20, lld, theos + `iPhoneOS16.5.sdk`, Mu-Silicium build
   dependencies.
3. Build the byron UEFI (`SILICIUM_UEFI.fd`) from the `device/uefi/byron`
   package and the phone's own DTB (supplied locally, never committed).
4. Build the HakiOS loader with the default `PAYLOAD_BASE=0xF0000000`; pack
   `BootShim + UEFI + loader` into a boot image with
   `arch/arm64/boot/mkboot.py --board byron`.
5. `fastboot boot` the image and confirm the framebuffer/menu. No writes.
6. Only after that: kernel, Darwin image, drivers, dual-boot.

Details and the exact commands are in [`docs/porting-plan.md`](docs/porting-plan.md).

## Target

- First verified target: **iOS 26.6.2 (23G90)**, arm64e, matching the K90
  reference port.
- The board package follows HakiOS' device-package format, so the same package
  can also be built against the Linux HakiOS tree without macOS. The K90
  Xcode-only workflow is not used as the base.

## Licensing

- The HakiOS board-package text follows the upstream HakiOS/MIT terms and the
  XNU-derived parts keep APSL 2.0.
- The Mu-Silicium platform package follows BSD-2-Clause-Patent.
- No Apple file, vendor firmware or phone-specific binary is distributed here.
  You supply your own IPSW and firmware from your own device.

HakiOS is an independent research project, not affiliated with Apple, Qualcomm
or Xiaomi. "Apple", "iOS", "XNU" and "iPhone" are named only to describe what
the code works with.
