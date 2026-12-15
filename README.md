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
| **Stage 4: Adreno 840v2 (`0x44050a31`) Hardware Metal & Liquid Glass** | **Verified on real hardware** — Mesa 26.2.5 (`libhakios-air.dylib` with A8xx CCU/cache barriers & `pixlodenable`) + `metal_driver.m` (`HakiosMetal.bundle`) + `RELEASE` UEFI (`byron-usb-hakios-release.img`, zero `DwcGetNextEvent` overlay): **Liquid Glass rendering working**, up to `9,461` GPU submissions / 5 s (`180 µs` avg), `21,370+` framebuffer swaps @ 120 Hz, `0` `backboardd`/`SpringBoard` crashes |
| **Stage 5: Peripherals (Wi-Fi / BT / Audio / Haptics / Battery / Backlight)** | Next — enable and validate remaining SM8850 peripherals already mapped in `board.dts` |

## Hardware Status

Real-hardware bringup status on **Xiaomi 17 Max (`byron`, SM8850)** running **iOS 26.6.2 (`23G90`)** purely in RAM:

| Subsystem | Hardware | Status | Notes |
| --- | --- | --- | --- |
| **CPU & Frequency** | SM8850 Oryon (`5× Oryon-M + 2× Oryon-L Prime` in XNU; Core 0 held by `xnuloader`) | **Working** | 7/7 SMP cores online; SCMI 4.0 boosts Domain 0 to 3.63 GHz (lvl 27) and Domain 1 to 4.40+ GHz (lvl 28) |
| **Memory & DDR** | 16 GB LPDDR5X (`7935 MB` XNU RAM window) | **Working** | RPMh DDR bandwidth vote `16383` on `MC0`/`SH0` (`ddr=2`); cleanly restored to `1024` on exit |
| **Display** | 1200×2608 120 Hz DSC AMOLED (`0xFC800000`) | **Working** | `MiniIOMobileFramebuffer` + `display-scan` (~121.4 Hz readout); `21,370+` swaps verified; clean screen with `RELEASE` UEFI |
| **GPU & Metal** | Adreno 840v2 (`0x44050a31`, Gen8.2.1) | **Working** | Full L1–L15 kernel bringup (GMU/HFI/SQE/ZAP PAS 13/DCVS 160–1200 MHz) + Mesa 26.2.5 (`libhakios-air.dylib`) + `HakiosMetal.bundle`; **Liquid Glass & icons hardware-rendered**, up to 9,461 submissions / 5 s, 0 `backboardd` crashes |
| **Touchscreen** | Synaptics S3910P (`synaptics,tcm-spi`, QUPv3 wrap4 SE0 / GPII 1) | **Working** | Live multi-touch at 1200×2608 (18×39 sensor) over 9.6 MHz SPI + SMMU SMR 5/6 |
| **Physical Buttons** | PMK8850 PON Gen3 + TLMM GPIO 101 | **Working** | Power, Volume Down, and Volume Up via SPMI Arbiter v8 + GPIO |
| **RTC** | PMK8850 RTC (`0x6100`) | **Working** | Read at boot; wall-clock offset synced with host epoch |
| **USB (Loader)** | Qualcomm DWC3 (`0xa600000`) | **Working** | USB 3.0 Super-Speed fastboot in `xnuloader`; stages 3.6 GiB `system26-prune.apfs` in **17.1 s** (~215 MB/s) |
| **Watchdog** | Qualcomm Haven Hypervisor virtual WDT | **Working** | Keeps device recoverable; dead-man switch safely cold-reboots back to Android when idle |
| **Backlight (Hardware DCS)** | Panel DCS `0x51` (`0x3fff` max) | **Not enabled yet** | `backlight=0` (software dimming); panel stays at bootloader brightness |
| **Battery / Fuel Gauge** | TI BQ27Z561 (`0x55`) / SC8585 (`0x6e`) | **Not enabled yet** | `battery=0`; iOS shows empty battery icon until enabled |
| **Wi-Fi** | WCN7860 "Peach v2" (`qcom,cnss-peach`, PCIe) | **Not enabled yet** | `wifi=0 pcie_wifi=0` |
| **Bluetooth** | WCN7860 "Ganges" (QUP3 SE5 UART) | **Not enabled yet** | `bt=0` (pins/supplies mapped in `board.dts`) |
| **Audio (Speakers / Mic)** | SM8850 ADSP + CS35L43 amps + WCD939x codec | **Not enabled yet** | `adsp=0 sound=0 mic=0` |
| **Haptics** | PMIH010x HV-Haptics (SPMI bus 1) | **Not enabled yet** | `haptic=0` (SPMI bus 1 / LRA params mapped in `board.dts`) |
| **Cameras** | S5KHP9 / OV50M / IMX882 / OV32D40 | **Not enabled yet** | `cam=0 cam8850=0` |
| **Cellular Modem** | SM8850 MPSS | **Not enabled yet** | `modem=0` |
| **Sensors** | ADSP / SSC sensors | **Not enabled yet** | `sensors=0` |
| **UFS Storage** | 512 GB UFS 4.1 (`ufshc@1d84000`) | **Read-only / RAM-only** | UEFI `UFSDxe` patched and working; iOS runs 100% in RAM with zero writes to phone storage |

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
