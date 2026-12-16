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
| **Stage 5: Peripherals, Performance, Battery & Audio (Backlight / Haptics / ADSP / Wi-Fi 7 / BT / CC / VM / 5G Cellular / 120 Hz + GPU + Thermal / Battery / DMIC Mic + Dual TFA9866 Speakers)** | **Verified on real hardware (Direct LPASS DMIC mic, Dual NXP TFA9866 stereo speakers, 24 MHz Mach timebase, 120 Hz zero-copy OLED, GPU/Metal batching & DCVS, TI BQ27Z561 battery + charging, Wi-Fi 7, 5G/LTE Cellular Data + UI, Backlight, Haptics, ADSP, Control Center, VM/kmem & BT A2DP working; voice calls & BT range drop deferred)** — **Stage 5g Audio & 24 MHz Timebase (`0010`)**: Dual NXP **TFA9866** stereo speakers (`0x34`/`0x35` on `i2c13`, `guard.c` HPF + software PCM attenuation, warm standby `< 1 ms` wake, non-overlapping ADSP playback/capture SMMU regions), **Direct LPASS DMIC** microphone (`TX2_DEC2` + `VA` DMIC clocks at 2.4 MHz, cleared reset `TX2/VA0 ADPT` registers for -72 dBFS quiet floor, `48,000 fps` `err=0` `0 reads short` `ring_overflows=0`), and **19.2 MHz → 24 MHz Mach timebase scaling** (`hakios_mach_timebase.h` + `locore.s` EL0 trap `-3/-4` fastpath so iOS 26 `CoreAudio` runs at exact `~48,000 fps` instead of `42,273 fps`, cutting speaker underruns from 60 → 1 and eliminating mic ring overflows); **Stage 5f Performance & Battery (`0009`)**, **SM8850 MPSS + IPA v5.5 5G/LTE Cellular**, **WCN786x Wi-Fi 7**, **Control Center (`CPU_SUBTYPE_ARM64E`)**, **VM/kmem**, **WCN7861 BT A2DP**, MIPI DCS backlight, PMIH010x HV-Haptics, dual-image ADSP, and `/private/var` seed all verified |

## Hardware Status

Real-hardware bringup status on **Xiaomi 17 Max (`byron`, SM8850)** running **iOS 26.6.2 (`23G90`)** purely in RAM:

| Subsystem | Hardware | Status | Notes |
| --- | --- | --- | --- |
| **CPU & Frequency** | SM8850 Oryon (`5× Oryon-M + 2× Oryon-L Prime` in XNU; Core 0 held by `xnuloader`) | **Working** | 7/7 SMP cores online (`park_small=0`); touch-aware `scmi_perf=3` schedutil (1.56/1.50 GHz touch floor, fast 100 ms idle drop, SM8850 82/88/94 °C die thermal stepping) + PSCI retention |
| **Memory, VM & DDR** | 16 GB LPDDR5X (`7935 MB` XNU RAM window) | **Working** | `ZONE_MAP_VA_SIZE=12 GB` + 8 GB `compressor_pool_size` cap (removed `vm_compression_limit=65536` -> eliminated Jetsam `code 0xc` storms, `0` kills, 7.4 GB each `kmem_data` range); `ramfs_getxattr` `Z_WAITOK` + `/private/var` pre-warmed seed |
| **Control Center & System Services** | iOS 26.6.2 (`23G90`) arm64e userland | **Working** | `CPU_SUBTYPE_ARM64E` reported by `cpuid.c`/`kern_machdep.c` (all Control Center modules populated); 192 host-prefixed symlinks fixed in `mkimage26.py`, `locationd`/`suggestd`/`backboardd` 0 crashes |
| **Display** | 1200×2608 120 Hz DSC AMOLED (`0xFC800000`) | **Working** | Zero-copy direct display (`fb_direct=1`, DPU `VIG0/VIG1` + `apps_smmu` bank 2, 0 SMMU faults, bounded 9 ms `shownUntil` scanout guard -> `0` GPU stall timeouts) + `MiniIOMobileFramebuffer` (`fb_hz=120`, sustained up to `118 fps` direct) + `INTF_1` ~120 Hz cadence; clean screen with `RELEASE` UEFI |
| **GPU & Metal** | Adreno 840v2 (`0x44050a31`, Gen8.2.1) | **Working** | Full L1–L15 + batched SMMU dirty flush (`~200 µs` map) + latency/touch-boost/thermal-capped DCVS (`160–902 MHz`, `gpu_perf_max=14`) + `gGPUSpare` background buffer pool + `GPU_PUSH_AGAIN_MS=4` + Mesa 26.2.5 (`libhakios-air.dylib` with `cbuf_written`, `is_shared` no-shadow, unbound texture/UBO slot zeroing, FB-switch flush & `u_blitter`/compute state invalidation) + `HakiosMetal.bundle` (zero-copy `'LA08'` import + 16 ms small-surface refresh); smooth Liquid Glass & gestures (`backboardd` CPU cut 4.7×, 0 crashes) |
| **Touchscreen** | Synaptics S3910P (`synaptics,tcm-spi`, QUPv3 wrap4 SE0 / GPII 1) | **Working** | Live multi-touch at 1200×2608 (18×39 sensor) over 9.6 MHz SPI + SMMU SMR 5/6 |
| **Physical Buttons** | PMK8850 PON Gen3 + TLMM GPIO 101 | **Working** | Power, Volume Down, and Volume Up via SPMI Arbiter v8 + GPIO |
| **RTC** | PMK8850 RTC (`0x6100`) | **Working** | Read at boot; wall-clock offset synced with host epoch |
| **USB (Loader)** | Qualcomm DWC3 (`0xa600000`) | **Working** | USB 3.0 Super-Speed fastboot in `xnuloader`; stages 3.6 GiB `system26-prune.apfs` in **17.1 s** (~215 MB/s) |
| **Watchdog** | Qualcomm Haven Hypervisor virtual WDT | **Working** | Keeps device recoverable; dead-man switch safely cold-reboots back to Android when idle |
| **Backlight & Sleep/Wake** | Panel MIPI DCS `0x51` (`7..8191`, 2-byte MSB-first, command mode) | **Working** | `backlight=2` drives DSI `0x9ac0000` v2.10 cleanly; `libhakios-brightness.dylib` (iOS 26 `CFDictionary` slider) and `libhakios-backlight.dylib` (`BLSHBacklightOSInterfaceProvider` sleep/wake) verified on hardware |
| **Wi-Fi 7** | WCN786x "Peach" (`17cb:110e`, SM8850 PCIe0) | **Working** | `pcie_wifi=4`: SM8850 PCIe0 + AOP QMP `wlan_pdc` (15/15) + `wifi_peach.c` (weak-symbol bridge to locally built `ath12k.o`) + iOS 26 `Apple80211` + `KEV_IEEE80211_CLASS` `MCLBYTES` fix; verified scanning (43 BSS), WPA2/WPA3 association, DHCP, Safari browsing (0 drops, 0 DMA failures), and BT coexistence |
| **Bluetooth** | WCN7861 "Brahma" (QUP3 SE5 UART `0x1994000`) | **Partially working (A2DP OK; range drop deferred)** | `bt=2 bt_delay=4`: 8 rails + `C1A_E0` + `brhbtfw20.mbn` + calibrated `brhbtnv20.b36` (`brhbcscal20.bin` + device `calibration.bin`, 79 segments) + `/chosen` Tag 2 `BD_ADDR` sync + runtime IBS wake/sleep + `0x34` PERI skip + `net_test name` (`"iPhone"`) + `BTAudioHALPlugin.driver`; **scanning, AirPods Pro pairing, and A2DP music playback work**; **known issue**: AirPods Pro link still disconnects under distance/obstruction (`reason=0x8` timeout, deferred for later RF/coex tuning) |
| **Haptics** | PMIH010x HV-Haptics (`HAP530_HV`, SPMI bus 1 `0x7f0/0x7f1/0x7f2`) | **Working** | `haptic=5` (`lra-period-us=5882`): calibrated 3-channel SPMI driver + `AHSFirmwareReadyNotifier` + `/dev/hakios-haptic` verified |
| **ADSP (Audio DSP)** | SM8850 Dual-Image PAS (`adsp_dtb` `0x24` + `adsp` `1`) | **Working** | `adsp=1`: TrustZone auth + boot in 5.1 s; GLINK `IPCRTR`/`adsp_apps` open, 11 QRTR services, GPR/SPF audio services up, clean TZ shutdown on exit |
| **Microphone** | Direct LPASS DMIC (`TX2_DEC2` + LPI DMIC0..5, TLMM EN 164/165) | **Working** | `mic=4`: 2.4 MHz VA DMIC clock, cleared `TX2/VA0 ADPT` (-72 dBFS quiet floor), +12 dB TX2 gain, priority-90 ADSP capture (`480`-frame / 10 ms periods, `48,000 fps`, `err=0`, `0 reads short`, `ring_overflows=0`) → `/dev/hakios-mic` (`Voice Memos` recording verified) |
| **Speakers** | Dual NXP TFA9866 (`0x34`/`0x35` on `i2c13@1980000`, `PRI_TDM_RX_0`) | **Working** | `sound=4`: full stereo TFA9866 init (`MANSTATE=9`, `SD0/SD1 LIVE`, warm standby `< 1 ms` wake), `guard.c` HPF + software PCM attenuation (`-8.0 dB` ceiling), 4×10 ms ADSP SPF periods + 24 MHz Mach timebase (`~48,000 fps` CoreAudio pacing, clean stereo chimes & playback) |
| **Battery / Fuel Gauge** | TI BQ27Z561 (`i2c@a94000`, `0x55`, GPIO 52/53) + PMIH010x CHGR (`0x726`) | **Working** | Strictly read-only open-drain GPIO I2C BQ27Z561 reader (8000 mAh design, `byron` `strategy_fg` 9700/98% curve, restores pins after every sample) + read-only SPMI bus 1 PMIH010x CHGR observer + DWC3 host-link + `AppleSMC`/`BatteryData` (`IOPMPowerSource`); real battery % and charging state verified in iOS 26.6.2 |
| **Cameras** | S5KHP9 / OV50M / IMX882 / OV32D40 | **Not enabled yet** | `cam=0 cam8850=0` |
| **Cellular Modem** | SM8850 MPSS + IPA v5.5 / GSI v5.0 | **Working (5G/LTE data & UI; voice/hotspot pending)** | `modem=1`: RAM-only MPSS/RMTFS/TFTP/QMI + SM8850 Android IPA v5.5 (BCM `x/y`, `0xb000` SRAM, QMI `0x21`, ep17/ep24) + `en1` 5G/LTE mobile data (`net_test cell`) + NAS UTF-8 carrier name + status bar 5G/bars (`sb_cellular.c`) + Settings → Cellular (`libhakios-cellular.dylib` `MobileGestalt_get_*` interpose + `23G90` `keep_sim_fields`); voice calls (VoLTE/IMS) and interactive Cellular/Hotspot toggles pending |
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
├── patches/
│   └── hakios-pudding/        staged HakiOS kernel & userland patches (0001–0011; no vendor blobs or external GPL objects)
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
