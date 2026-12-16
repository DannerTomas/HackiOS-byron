# Detailed Bringup Progress (`byron` — Xiaomi 17 Max)

**English** | [简体中文](progress_zh-CN.md) | [← Back to README](../README.md)

This document tracks the detailed stage-by-stage bringup notes, hardware measurements, and patch index for **HakiOS / HackiOS** (`XNU 12377.121.6` + `iOS 26.6.2 / 23G90`) running **RAM-only** on Xiaomi 17 Max (`byron`, SM8850 "Canoe").

## Stage Log

### Stage 0 — Hardware Inventory & Board Package
- Audited 50/50 reserved-memory ranges (0 overlaps); see [`docs/hardware-byron.md`](hardware-byron.md).
- Created HakiOS board package (`device/hakios/byron/{board.dts,soc.dtsi}`) passing `tools/boards.py check`.
- Built Mu-Silicium UEFI (`device/uefi/byron`, both `DEBUG` and `RELEASE`) + deterministic vendor DXE patcher (`tools/patch_byron_dxe.py`) and Android boot v0 packer (`tools/pack_byron_boot.py`).

### Stage 1 — RAM-only UEFI & `xnuloader` USB Fastboot
- **SMMUv2 handoff (`PlatformSecLib`)**: Enabled `ArmSmmuDetach` preserving all 11 `NAMEDNODE_Display` MDP stream IDs while clearing stale ABL SMRGs (UFS `0x60`, USB0 `0x40`) to prevent ARM SMMUv2 `MULTI-HIT` faults.
- **XPU-locked SPMI guard (`SpmiGuardDxe`)**: Wraps Qualcomm SPMI protocol calls so XPU-protected channels fail gracefully.
- **Vendor DXE binary patches (`tools/patch_byron_dxe.py`)**:
  - `UFSDxe`: exit UniPro HIBERN8 before `DME_PEER_GET(0x0002)`, ignore stale software hibern8 flag, wake W-LU `0xD0` via `START STOP UNIT`.
  - `TzDxeLA`: set `LoadSecureAppsDone = 1` on chainloaded boot.
  - `UsbConfigDxe`: skip `HAL_IOMMU` `"USB0"` detach.
  - `ButtonsDxe`: map scan code `0x102` → Enter (`0x0d`).
- **SMBIOS / `DDRInfoDxe` ABI fix**: switched `SmBiosTableLib` to `SmBiosTableLibNull` due to SM8850 `DDRInfoDxe` protocol rev `0x80000` vtable shift.
- **Verified on hardware**: `XNULOADER v3 | UEFI recovery`, `1200×2608 @ 0xFC800000`, `18D1:D00D` USB 3.0 fastboot (`~215 MB/s`), `get_staged` RAM log OK, zero UFS writes.

### Stage 2 — XNU `12377.121.6` Kernel, SMP & Core Board Drivers
- **Verified on hardware**: 7/7 SMP cores online (`5× Oryon-M + 2× Oryon-L Prime`; Core 0 held by `xnuloader`), `7935 MB` RAM window, APFS ramdisk mounted, PID 1 `/sbin/launchd` shell reached.
- Drivers verified: `display-scan` (`121.4 Hz`), `scmi-perf` dual-cluster DVFS, `ddr-rpmh`, `buttons-pmic` (PMK8850 PON Gen3 + TLMM GPIO 101, 0/628 failed), `PMK8850 RTC`, `Synaptics S3910P` TouchComm SPI (`1200×2608`, 9.6 MHz SPI + SMMU SMR 5/6).

### Stage 3 & Stage 4 — Adreno 840v2 GPU, iOS 26.6.2 (`23G90`) & Hardware Metal
- **Adreno 840v2 (`0x44050a31`, Gen8.2.1)**: L1–L15 bringup passed (GMU/HFI/SQE/ZAP PAS 13/DCVS 160–1200 MHz).
- **iOS 26.6.2 (`23G90`)**: 3.6 GiB `system26-prune.apfs` staged in `17.1 s` over USB 3.0; FIPSPOST 23/23 passed; booted cleanly to SpringBoard Home Screen & App Library.
- **Hardware Metal & Liquid Glass**: Mesa 26.2.5 (`libhakios-air.dylib` with A8xx CCU/cache barriers & `pixlodenable`) + `HakiosMetal.bundle` + `RELEASE` UEFI (`byron-usb-hakios-release.img`, eliminating `DwcGetNextEvent` debug prints on framebuffer); up to `9,461` GPU submissions / 5 s, `0` `backboardd`/`SpringBoard` crashes.

### Stage 5 — Peripherals, Performance, Battery, Audio & Display Sync

| Sub-stage | Patch | Summary & Verified Results |
| --- | --- | --- |
| **5a: Backlight, Haptics, ADSP** | `0004` | MIPI DCS `0x51` (`7..8191`, 2-byte MSB-first) via DSI `0x9ac0000` v2.10 + `libhakios-brightness.dylib` & `libhakios-backlight.dylib` (slider + sleep/wake); PMIH010x HV-Haptics (`HAP530_HV`, `lra-period-us=5882`); SM8850 dual-image PAS ADSP (`adsp_dtb` `0x24` + `adsp` `1`, 5.1 s boot, 11 QRTR services, GPR/SPF ready) |
| **5b: Bluetooth (WCN7861)** | `0006` | `bt=2 bt_delay=4`: 8 rails + `C1A_E0` + `brhbtfw20.mbn` + calibrated `brhbtnv20.b36` (79 segments) + `/chosen` Tag 2 `BD_ADDR` + runtime IBS + `0x34` PERI skip + `BTAudioHALPlugin.driver`; scanning, AirPods Pro pairing & A2DP playback work (**known issue**: disconnects under distance/obstruction, `reason=0x8`, deferred) |
| **5c: Wi-Fi 7 (WCN786x)** | `0005` | `pcie_wifi=4`: SM8850 PCIe0 + AOP QMP `wlan_pdc` (15/15) + `wifi_peach.c` (weak-symbol bridge to local `ath12k.o`) + iOS 26 `Apple80211` + `KEV_IEEE80211_CLASS` `MCLBYTES` fix; scanning (43 BSS), WPA2/WPA3, DHCP, Safari browsing (0 drops, 0 DMA errors) & BT coex verified |
| **5d: Control Center, VM & Seed** | `0007` | `CPU_SUBTYPE_ARM64E` in `cpuid.c`/`kern_machdep.c` (full Control Center); `ZONE_MAP_VA_SIZE=12 GB` + 8 GB `compressor_pool_size` cap (0 Jetsam `code 0xc` kills); 192 host-prefixed symlinks fixed in `mkimage26.py`; `ramfs_getxattr` `Z_WAITOK`; `/private/var` pre-warmed seed |
| **5e: 5G/LTE Cellular** | `0008` | `modem=1`: RAM-only MPSS/RMTFS/TFTP/QMI + SM8850 Android IPA v5.5 (BCM `x/y`, `0xb000` SRAM, QMI `0x21`, ep17/ep24) + `en1` 5G/LTE data + NAS UTF-8 carrier name + status bar 5G/bars (`sb_cellular.c`) + Settings → Cellular (`libhakios-cellular.dylib` + `keep_sim_fields`); VoLTE/IMS voice calls & interactive toggles pending |
| **5f: 120 Hz Direct Display, GPU/Thermal & Battery** | `0009` | Zero-copy DPU direct display (`fb_direct=1`, `VIG0/VIG1` + `apps_smmu` bank 2, 0 SMMU faults); batched GPU SMMU flush (`~200 µs`); touch-aware CPU `scmi_perf=3` & GPU DCVS (`160–902 MHz`, 82/88/94 °C thermal steps); `gGPUSpare` background pool; strictly read-only TI BQ27Z561 fuel gauge (`i2c@a94000`, `0x55`, 8000 mAh, `strategy_fg` 9700/98%) + PMIH010x CHGR (`0x726`) → `IOPMPowerSource` |
| **5g: DMIC Mic, Dual TFA9866 Speakers & 24 MHz Timebase** | `0010` | Direct LPASS DMIC (`TX2_DEC2`, 2.4 MHz VA clock, cleared `TX2/VA0 ADPT` for -72 dBFS floor, +12 dB gain, `48,000 fps`, `err=0`, `0 reads short`, `ring_overflows=0`); Dual NXP TFA9866 stereo speakers (`0x34`/`0x35` on `i2c13`, `MANSTATE=9`, warm standby `< 1 ms`, `guard.c` HPF + `-8.0 dB` PCM ceiling); **19.2 MHz → 24 MHz Mach timebase scaling** (`hakios_mach_timebase.h` + `locore.s` EL0 `-3/-4` fastpath) fixing iOS 26 `CoreAudio` 42,273 fps clamp → exact `~48,000 fps` (`underruns: 60 → 1`) |
| **5h: Mesa/AIR Sync, Zero-Copy `'LA08'` & Bounded Scanout Guard** | `0011` | Mesa 26.2.5 `0010` (`cbuf_written`), `0011` (`is_shared` no-shadow), `0019` (`fd_context_all_dirty` + unbound texture slot zeroing), `0021` (`zero_ubo_mem`); `air_metal.c` FB-switch `pipe->flush()` & `u_blitter`/compute state invalidation; `drawable.m` zero-copy `'LA08'` import; `metal_driver.m` full hash + 16 ms refresh on small fallback surfaces; bounded 9 ms `shownUntil` scanout guard (`0` GPU timeouts, sustained `118 fps` direct display) |

## Patch Index (`patches/hakios-pudding/`)

| Patch | Purpose |
| --- | --- |
| `0001-scmi-perf-mpidr-topology.patch` | SM8850 Oryon MPIDR topology & SCMI perf domains |
| `0002-ios26-linux-build-and-bluetool.patch` | Linux cross-build fixes & BlueTool shim |
| `0003-ios26-23g90-hooks-ycbcr500-mkjobs.patch` | iOS 26.6.2 (`23G90`) hooks, YCbCr `500`, `mkjobs.py` |
| `0004-stage5-backlight-bt-ios26.patch` | Backlight, Haptics, ADSP & early BT bringup |
| `0005-stage5c-wifi7-wcn786x-peach-ios26.patch` | WCN786x Wi-Fi 7 (`wifi_peach.c` + `Apple80211`) |
| `0006-stage5b-bt-wcn7861-shim-bdaddr-audiohal.patch` | WCN7861 BT firmware/cal, `BD_ADDR`, `BTAudioHALPlugin` |
| `0007-stage5d-arm64e-cc-vm-kmem-var-seed.patch` | `CPU_SUBTYPE_ARM64E`, VM/kmem stability & `/private/var` seed |
| `0008-stage5e-cellular-sm8850-ipa55-ios26-ui.patch` | SM8850 MPSS, IPA v5.5, 5G data, status bar & Settings UI |
| `0009-stage5f-gpu-120hz-thermal-battery.patch` | Zero-copy 120 Hz DPU, GPU/CPU thermal DCVS & BQ27Z561 battery |
| `0010-stage5g-dmic-mic-tfa9866-speakers-24mhz-timebase.patch` | Direct LPASS DMIC, Dual TFA9866 stereo speakers & 24 MHz timebase |
| `0011-stage5h-display-mesa-metal-sync.patch` | Mesa `0010/0011/0019/0021`, AIR sync, zero-copy `'LA08'` & `shownUntil` guard |
