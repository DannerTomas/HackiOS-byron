# HakiOS / HackiOS on Xiaomi 17 Max (`byron`)

**English** | [简体中文](README_zh-CN.md)

Porting workspace for bringing **HakiOS / HackiOS** (Apple's XNU kernel plus a
Darwin user space laid out from an IPSW) to the **Xiaomi 17 Max**, codename
`byron`, model `2605EPN8EC` (Qualcomm SM8850 "Canoe", Adreno 840v2, 1200×2608
120 Hz DSC display).

The work follows the [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel)
porting model and builds on SM8850 community bringup experience (`infiniti` /
`pudding` / `myron`). All early bringup stages run **RAM-only** via
`fastboot boot` with zero writes to phone storage.

## Status

| Stage / Item | State |
| --- | --- |
| Hardware inventory & reserved-memory audit | **Done** — 50/50 reserved ranges covered, 0 overlaps ([`docs/hardware-byron.md`](docs/hardware-byron.md)) |
| HakiOS board package (`board.dts`, `soc.dtsi`) | **Done** — `tools/boards.py check` passes |
| Mu-Silicium UEFI (`byronPkg`) + DXE patcher | **Done** — both `DEBUG` and `RELEASE` builds pass (`tools/patch_byron_dxe.py`, `tools/pack_byron_boot.py`) |
| **Stage 1: RAM-only UEFI + `loader.efi` USB fastboot** | **Verified on real hardware** — full DXE bringup → Project Silicium logo → `XNULOADER v3 \| UEFI recovery` (`1200×2608 @ 0xFC800000`, `watchdog enable=0`, `xnuloader` `18D1:D00D` USB fastboot + `get_staged` log OK) |
| **Stage 2: XNU 12377 kernel + SMP + board drivers (RAM-only)** | **Verified on real hardware** — `Darwin Kernel Version 12377.121.6` booted over `xnuloader` (`7/7` SMP cores online, `7935 MB` RAM window, APFS ramdisk mounted, PID 1 `/sbin/launchd` shell reached; `display-scan` 121.4 Hz, `scmi-perf` domains 0/1 max level, `ddr-rpmh`, `buttons-pmic` 0/628 failed, `PMK8850 RTC`, and `Synaptics S3910` TouchComm SPI 1200×2608 all verified + clean return to `xnuloader`) |
| **Stage 3: Adreno 840v2 GPU & iOS 26.6.2 (`23G90`) user space (RAM-only)** | **Verified on real hardware** — Adreno 840v2 L1–L15 bringup passed (`chip 0x44050a31`, GMU/HFI/SQE/ZAP PAS 13/DCVS 160–1200 MHz); **iOS 26.6.2 (`23G90`) booted purely in RAM to SpringBoard Home Screen & App Library** (3.6 GiB `system26-prune.apfs` staged in 17.1 s over USB 3.0, FIPSPOST 23/23 passed, `4,971+` framebuffer swaps @ 120 Hz, live Synaptics touch + buttons, clean return to `xnuloader`) |
| **Stage 4: Adreno Gen8 (`0x44050a31`) Metal / Liquid Glass & Peripherals** | Next — A8xx Metal backend (or Turnip Vulkan `metal2vulkan` bridge) for Liquid Glass/vibrancy blur (current `HakiosMetal.bundle` targets A6xx `0x6030500`), plus Wi-Fi/BT/Audio/Backlight |

### Key Stage 1 Bringup Fixes (SM8850 / `byron`)

- **SMMUv2 handoff (`PlatformSecLib`)**: Enabled `ArmSmmuDetach` while
  preserving all 11 `NAMEDNODE_Display` MDP stream IDs, clearing stale ABL
  SMRGs (e.g. UFS `0x60`, USB0 `0x40`) so `HALIOMMU` does not create duplicate
  SMR entries (`MULTI-HIT` DMA fault).
- **XPU-locked SPMI guard (`SpmiGuardDxe`)**: Wraps Qualcomm `SPMI` protocol
  calls so XPU-protected channels fail gracefully instead of causing synchronous
  aborts during `SPSSDxe` / `UsbConfigDxe`.
- **Vendor DXE binary patcher (`tools/patch_byron_dxe.py`)**: Deterministic,
  opcode-verified patcher generating `.patched.efi` locally without modifying
  stock binaries:
  - `UFSDxe`: exit UniPro HIBERN8 before `DME_PEER_GET(0x0002)`, ignore stale
    software hibern8 state, and wake W-LU `0xD0` via `START STOP UNIT` (Active).
  - `TzDxeLA`: mark `LoadSecureAppsDone = 1` to avoid reloading TA apps on
    chainloaded boot.
  - `UsbConfigDxe`: skip `HAL_IOMMU` `"USB0"` detach during handoff.
  - `ButtonsDxe`: map scan code `0x102` → Enter (`0x0d`).
- **SMBIOS / `DDRInfoDxe` ABI mismatch (`byron.dsc`)**: SM8850 `DDRInfoDxe`
  exposes protocol revision `0x80000` with shifted vtable slots relative to
  rev `0x70000` `EFIDDRGetConfig.h`; switching `SmBiosTableLib` to
  `SmBiosTableLibNull` prevents stack corruption in `SmBiosTableDxe`.
- **Read-only Stage 1 safety**: `XnuLoader` and `loader.efi`
  (`-DLOADER_NO_LOGDUMP_WRITE`) keep all logs in RAM; nothing is written to UFS.

## Layout

```text
.
├── device/
│   ├── hakios/byron/          HakiOS device package: board.dts, soc.dtsi, notes
│   └── uefi/byron/            Mu-Silicium platform package (byronPkg, source only)
├── docs/
│   ├── hardware-byron.md      sanitized hardware & memory-map notes
│   └── porting-plan.md        WSL build instructions, Stage 1–5 roadmap
├── scripts/
│   ├── check-privacy.py       refuses to commit device-identifying material
│   └── install-hooks.sh       installs the local pre-commit privacy hook
├── tools/
│   ├── patch_byron_dxe.py     deterministic SM8850 vendor DXE patcher
│   ├── pack_byron_boot.py     Android boot v0 packer & verifier (BootShim + FD + XNUP + DTB)
│   ├── check_reserved_ranges.py  UEFI MemoryMapLib vs reserved-memory validator
│   └── ...                    FDT/DTBO parsers and helpers
├── .gitignore                 ignores private dumps, firmware, images, upstream clones
├── README.md
└── README_zh-CN.md
```

`upstream/` (cloned HakiOS / Mu-Silicium trees), `device-dump/` (everything
pulled from the phone) and `notes/` are **local only** and gitignored. They are
required locally for builds but must never be pushed.

## Privacy rule

This repository intentionally contains **no unit-specific fingerprint** and **no
proprietary vendor binaries**:

- no serial number, IMEI/MEID, Wi-Fi or Bluetooth MAC address;
- no panel cell ID / OLED write-protection data;
- no exact build fingerprint or system identity string;
- no live DTB/DTS, props dump, boot/vendor_boot image, modem/bluetooth image, or
  vendor `.efi`/`.depex` firmware.

Before committing, run:

```sh
python3 scripts/check-privacy.py
```

Install the tracked pre-commit hook once per clone:

```sh
sh scripts/install-hooks.sh
```

## Build & Boot Overview

1. Set up WSL2 + Ubuntu 24.04 with `clang-19`/`20`, `lld`, `nasm`, `dtc`, and
   `theos` + `iPhoneOS16.5.sdk`.
2. Patch local `byron` vendor DXEs with `tools/patch_byron_dxe.py` and build
   `SILICIUM_UEFI.fd` (`DEBUG` or `RELEASE`) from `device/uefi/byron`.
3. Build HakiOS `loader.efi` (with `-DLOADER_NO_LOGDUMP_WRITE` for Stage 1
   RAM-only testing) and pack `BootShim + SILICIUM_UEFI.fd + byron-usb.payload +
   device-tree.dtb` via `tools/pack_byron_boot.py`.
4. Boot purely in RAM:
   ```powershell
   adb reboot bootloader
   fastboot boot device-dump\build\uefi\byron-usb-hakios.img
   fastboot -s xnuloader get_staged xnuloader-log.txt
   ```
5. Stage 2 & 3: build the HakiOS XNU `12377.121.6` kernel (`TOOLCHAIN=llvm`),
   unpack the official iOS 26.6.2 (`23G90`) IPSW (`pacstrip`, `fips26.py`,
   `inj26.sh`, `root26-darwin.sh`, `mkimage26.py --prune`), and boot purely in
   RAM via `byron-usb-hakios-release.img` (use the `RELEASE` UEFI image to
   avoid `UsbDeviceDxe` `DwcGetNextEvent` debug prints on the framebuffer).

Full step-by-step commands are documented in [`docs/porting-plan.md`](docs/porting-plan.md).

## Target

- Target Darwin / iOS userland: **iOS 26.6.2 (23G90)**, arm64e, matching the
  SM8850 community reference ports.
- Uses HakiOS' Linux-buildable device-package layout (`board.dts` + `soc.dtsi`),
  requiring no macOS host.

## Licensing

- The HakiOS board-package text follows upstream HakiOS/MIT terms, and
  XNU-derived parts keep APSL 2.0.
- The Mu-Silicium platform package follows BSD-2-Clause-Patent.
- No Apple file, vendor firmware, or phone-specific binary is distributed here;
  supply your own IPSW and firmware from your own device.

HakiOS is an independent research project, not affiliated with Apple, Qualcomm,
or Xiaomi. "Apple", "iOS", "XNU", and "iPhone" are named only to describe what
the code works with.
