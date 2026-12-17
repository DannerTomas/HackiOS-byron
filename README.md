# HakiOS / HackiOS on Xiaomi 17 Max (`byron`)

**English** | [简体中文](README_zh-CN.md)

Porting workspace for bringing **HakiOS / HackiOS** (Apple's XNU `12377.121.6` kernel + iOS `26.6.2` / `23G90` user space) to the **Xiaomi 17 Max** (`byron`, model `2605EPN8EC`, Qualcomm SM8850 "Canoe", Adreno 840v2, 1200×2608 120 Hz DSC OLED).

All stages run **100% RAM-only** via `fastboot boot` + `xnuloader` with **zero writes to phone storage**. For full stage logs, register notes, and the `0001–0015` patch index, see **[`docs/progress.md`](docs/progress.md)**.

## Bringup Roadmap

- [x] **Stage 0** — Hardware inventory, 50/50 reserved-memory audit, board DTS & UEFI (`byronPkg`)
- [x] **Stage 1** — RAM-only UEFI (`RELEASE` / `DEBUG`) + `xnuloader` USB 3.0 fastboot (`~215 MB/s`)
- [x] **Stage 2** — XNU `12377.121.6` kernel, 7/7 SMP cores, Synaptics touch, buttons & RTC
- [x] **Stage 3 & 4** — Adreno 840v2 GPU, iOS `26.6.2` (`23G90`) SpringBoard & Hardware Metal / Liquid Glass
- [x] **Stage 5a–5h** — Backlight, Haptics, ADSP, Wi-Fi 7, BT A2DP, Control Center, VM, 5G Data, 120 Hz Direct Display, Battery, DMIC Mic & Dual Speakers
- [ ] **Stage 6** — SM8850 Titan 1080 Cameras (all 4 sensors HW-verified; iOS `Camera.app` live-verified with `1x` `S5KHP9` + `AK7316` AF, `0.5x` `OV50M40`, Front `OV32D40` upright preview/photos, `0.5x`/`1x` platter & still capture; `IMX882` tele UI pending) & ADSP/SSC Sensors

## Hardware Status

Legend: 🟢 Working · 🟡 Partial / In Progress · 🔴 Not Enabled

| Subsystem | Hardware | Status | Notes |
| --- | --- | --- | --- |
| **CPU & DVFS** | SM8850 Oryon (`5M + 2L` in XNU) | 🟢 Working | 7/7 cores online, touch-aware `scmi_perf=3` & thermal stepping |
| **Memory & VM** | 16 GB LPDDR5X (`7935 MB` XNU) | 🟢 Working | 12 GB zone map, 0 Jetsam storms, `/private/var` seed |
| **Display** | 1200×2608 120 Hz DSC OLED | 🟢 Working | Zero-copy DPU direct scanout (`fb_direct=1`, up to `118 fps`) |
| **GPU & Metal** | Adreno 840v2 (`0x44050a31`) | 🟢 Working | Mesa 26.2.5 + `HakiosMetal` + zero-copy `'LA08'`, smooth Liquid Glass |
| **Touchscreen** | Synaptics S3910P (SPI) | 🟢 Working | Live multi-touch at 1200×2608 |
| **Backlight & Sleep** | MIPI DCS `0x51` (DSI v2.10) | 🟢 Working | Brightness slider + power-button sleep/wake |
| **Buttons & RTC** | PMK8850 PON Gen3 + GPIO 101 | 🟢 Working | Power, Vol−, Vol+ & wall-clock sync |
| **USB (Loader)** | Qualcomm DWC3 USB 3.0 | 🟢 Working | Stages 3.6 GiB system image in `17.1 s` |
| **Haptics** | PMIH010x HV-Haptics (`HAP530_HV`) | 🟢 Working | Calibrated 3-channel SPMI + `/dev/hakios-haptic` |
| **ADSP** | SM8850 Dual-Image PAS | 🟢 Working | TrustZone auth, GLINK/QRTR/SPF audio services |
| **Microphone** | Direct LPASS DMIC (`TX2_DEC2`) | 🟢 Working | `48 kHz`, -72 dBFS quiet floor, `Voice Memos` verified |
| **Speakers** | Dual NXP TFA9866 (`0x34`/`0x35`) | 🟢 Working | Stereo output + 24 MHz Mach timebase (`~48,000 fps`, clean playback) |
| **Battery & Charging** | TI BQ27Z561 + PMIH010x CHGR | 🟢 Working | Read-only I2C fuel gauge (8000 mAh) + live charging state |
| **Wi-Fi 7** | WCN786x "Peach" (PCIe0) | 🟢 Working | WPA2/WPA3, DHCP, Safari browsing & BT coex |
| **Cellular (5G/LTE)** | SM8850 MPSS + IPA v5.5 | 🟡 Partial | 5G/LTE data, status bar & Settings UI OK; VoLTE voice & hotspot pending |
| **Bluetooth** | WCN7861 "Brahma" (UART) | 🟡 Partial | Scan, AirPods Pro pairing & A2DP OK; range drop (`0x8`) deferred |
| **UFS Storage** | 512 GB UFS 4.1 | 🟡 Read-only | Patched in UEFI; iOS runs 100% in RAM (zero storage writes) |
| **Cameras** | SM8850 Titan 1080 (`S5KHP9` / `IMX882` C-PHY3; `OV50M40` / `OV32D40` D-PHY4) | 🟢 Working | All 4 sensors HW-verified; iOS `Camera.app` `1x` Wide (`S5KHP9` + `AK7316` AF), `0.5x` Ultra-Wide (`OV50M40`), Front (`OV32D40`) preview, bidirectional `0.5x`/`1x` platter, smooth zoom dial & still photo capture all live-verified (`IMX882` tele UI pending) |
| **Sensors** | ADSP / SSC sensors | 🔴 Not enabled | `sensors=0` |

> Full technical breakdown & patch notes: **[`docs/progress.md`](docs/progress.md)** · Hardware map: **[`docs/hardware-byron.md`](docs/hardware-byron.md)**

## Layout

```text
.
├── device/
│   ├── hakios/byron/          HakiOS device package: board.dts, soc.dtsi
│   └── uefi/byron/            Mu-Silicium platform package (byronPkg, source only)
├── docs/
│   ├── progress.md            Detailed stage-by-stage progress & patch index (EN / ZH)
│   ├── hardware-byron.md      Sanitized hardware & memory-map notes
│   └── porting-plan.md        WSL build instructions & roadmap
├── patches/
│   └── hakios/                Clean staged patches (0001–0015; no vendor blobs)
├── scripts/
│   ├── check-privacy.py       Pre-commit privacy check (blocks device fingerprints)
│   └── install-hooks.sh       Installs local pre-commit hook
├── tools/                     DXE patcher, boot packer, reserved-memory checker
├── README.md
└── README_zh-CN.md
```

`upstream/`, `device-dump/`, and `notes/` are **local only** (gitignored) and must never be pushed.

## Privacy Rule

No unit-specific fingerprint (serial, IMEI/MEID, MAC, panel ID, build fingerprint) and no proprietary vendor binary (live DTB, firmware, `.efi`, IPSW) is committed. Before committing, run:

```sh
python3 scripts/check-privacy.py
```

## Quick Build & Boot

1. Set up WSL2 Ubuntu 24.04 with `clang-20`, `lld`, `nasm`, `dtc`, and `theos` (`iPhoneOS16.5.sdk`).
2. Patch local vendor DXEs (`tools/patch_byron_dxe.py`), build `RELEASE` UEFI (`device/uefi/byron`), and pack `byron-usb-hakios-release.img` (`tools/pack_byron_boot.py`).
3. Apply `patches/hakios/0001..0015` onto the upstream HakiOS tree, build XNU `12377.121.6` (`TOOLCHAIN=llvm`), and stage `system26-prune.apfs` + payload purely in RAM via `xnuloader` (`fastboot boot` → `oem ramdisk` → `stage` → `oem run`).

Full commands are documented in [`docs/porting-plan.md`](docs/porting-plan.md).
