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

### Stage 6 — SM8850 Titan 1080 Camera Bring-up (`0012`, `0013`, `0014`, `0015`)
- **Phase 1 (Hardware-Verified)**:
  - Verified `byron` sensor power rails (RPMh VRM `BOB2` + `PM8010@c` LDOs with SPMI-1 RO telemetry), `cambistmclkcc` 19.2 MHz XO MCLKs, and bit-bang QUPv3 I2C Chip IDs for both D-PHY4 cameras: Front `OV32D40` (`slot 1`, `0x5632 @ 0x300a`) and Rear Ultra-Wide `OV50M40` (`slot 2`, `0x504d @ 0x300b`).
  - Verified Titan 1080 `TPG15 -> CSID0 -> VFE0 (WM 0x17 @ 0x2c00) -> apps_smmu (SID 0x1c00, ctx 79) -> DDR` RAW10 DMA (`frames=3`, 0 SMMU faults).
- **Phase 2 — Live MIPI CSI-2 Breakthrough (Hardware-Verified)**:
  - Extended `components/camera/tools/camsensor.py` to decode SM8850 `byron` V6.1.4 sensormodule `.bin` files into local `RWCTAB02` tables (`camera-ov32d40.tab`, `camera-ov50m40.tab`, GBRG Bayer, black level 64).
  - Identified SM8850 Titan 1080 (`CSID1080`) hardware quirks via `camera.ko` & `camcc-canoe.ko` reverse-engineering + live sweep:
    1. `CSI2_RX_CFG0` `phy_sel` is **1-based (`csiphy_idx + 1`)**, not 0-based (`CSIPHY2 -> 3`, `CSIPHY4 -> 5`).
    2. `CSIPHY v2.4.0` D-PHY4 clock lane requires `0x0e28 = 0x04` (`CSIPHY_V240_CLK_EN_SEL`) to bring lane status `0xd3 -> 0xd4`.
    3. `CSID_BUF_DONE_CLEAR` & `CSID_RDI0_IRQ_CLEAR` require `CSID_IRQ_CMD (0x110) = 1`; each `SOF` frame-buffer rotation requires **`CSID_AUP_CMD (0x118)` + `CSID_RUP_CMD (0x114)` + `CSID_RUP_AUP_CMD (0x11c) = 1`**.
    4. Keeping `camcc` GDSCs/PLLs warm across sensor switches (matching `camcc-canoe.ko` critical CBCRs & Android `cam_crm`) eliminates Run-2 `TFE0`/`CAMNOC` re-entry bus hangs; `camcc_pll0` & `camcc_pll3` lock cleanly (`mode=0xe0000005`) via Lucid Evo `RESET_N=1 -> OPMODE=1` preserving hardware `PROCESS_CAL_L_VAL`.
- **Phase 3 — `/dev/hakios-camera` Darwin Driver & Headless End-to-End Self-Test (`cam8850=6/7`, Hardware-Verified)**:
  - Implemented full `hakios_camera_frame` (120 B) / `hakios_camera_command` (24 B) `/dev/hakios-camera` cdevsw (`cam8850=6`) compatible with `libhakios-capture.dylib` (`cameracaptured`) & `libhakios-camapp.dylib` (`Camera.app`), including 3-slot `kmem_alloc` ring buffer, atomic `REGS_OV16` group-hold AE/VTS control, rear↔front switching, and 1.5 s idle sensor power-down.
  - Silent/dark headless self-test (`cam8850=7`, `bl_level=0 adsp=0 haptic=0`) achieved **`rear1=PASS front=PASS rear2=PASS => ALL_PASS`**:
    - Rear `OV50M40` mode 1 (`4096×3072` RAW10 @ 30 fps, `CSIPHY2`): `bd=6/6`, `sof=6`, `279 ms`, `rx_err=0`, `0` SMMU faults, all 3 ring slots `sent=0` (`3,932,160` real words/slot), `ae=1/1`.
    - Front `OV32D40` mode 1 (`3264×2448` RAW10 @ 30 fps, `CSIPHY4`): `bd=6/6`, `sof=6`, `283 ms`, `rx_err=0`, `0` SMMU faults, all 3 ring slots `sent=0` (`2,496,960` real words/slot), `ae=1/1`.
    - Rear `OV50M40` 2nd switch (`rear2`): `bd=4/4`, `sof=4`, `212 ms`, `rx_err=0`, all 3 slots `sent=0`.
  - **Phase 4 — iOS 26.6.2 `Camera.app` Live Preview, Factory V6.1.4 Color & Aspect Ratio (`0013`, Hardware-Verified)**:
    - **Userland stability (`inject_capture.c` + system image)**: Restored 17 essential Camera / CoreImage / PortraitFilters `.metallib` files in local `system26-prune.apfs`; decoupled `flashlight_done`/`camera_done`; hooked both `BWFigCaptureDeviceVendor` factories; capped `23G90` noise-reduction/fusion scheme `4 → 2 (GNR)` and aligned `CMCapture` compression caps (`0` `cameracaptured` crashes).
    - **Default rear camera & boot power (`camera_device.c` + `run.c`)**: Added `camera-front = 1` under `/arm-io/isp` in UEFI DT; stopped starting camera workers inside `device_request_streams()` (deferring to `stream_start()` and stopping in `device_relinquish_streams()`), fixing default-front startup and boot-time front-camera waste.
    - **Factory V6.1.4 color tuning & Bayer fix (`camtuning.py`, `camsensor.py`, `camera_sm8850.c`)**: Added Qualcomm Chromatix **Parameter Parser V6.1.4** (`cc14_ipe_v2` CCM + `lsc502_tfe_v2` 17×13 LSC) extraction to `camtuning.py` (generating local `camera-ov50m40.isp` with 27 CCM / 8 LSC and `camera-ov32d40.isp` with 22 CCM / 8 LSC); fixed `camsensor.py` `parse_v6()` CFA offset from `mw[7]` → `mw[1]` (`BGGR` = `3` across all modes of both sensors), eliminating severe green/purple tint.
    - **Aspect ratio & `AppleM2ScalerCSCDriver` (`MiniM2Scaler.cpp` + `inject_capture.c`)**: Ported `AppleM2ScalerCSCDriver` into XNU IOKit; hooked `-[BWPixelTransferNode renderSampleBuffer:forInput:]` to resolve live output dimensions (`1200×2608`) from `output.liveFormat/videoFormat/resolvedVideoFormat` and inject aspect-preserving `FinalCropRect` (`0.000, 0.193, 1.000×0.614`), eliminating vertical `1.63×` stretching.
    - **Preview stall reduction (`camera_sm8850.c`)**: Brought up `csiphy_dphy4_up()` before `CSID0/VFE0` arm; added 2 ms `CSID0+VFE0` soft re-arm on `0x91e04` stalls (replacing 3.5–4.5 s full restarts); wrote `0x3840` (`VTS[23:16]`) and deferred I2C exposure updates off `SOF`; kept `darwin_frames_done` monotonic across soft re-arms.
    - **Verified on hardware**: Default rear `OV50M40` preview & front `OV32D40` switching work with natural color, accurate aspect ratio, minimal stalls, and `4032×2268` still capture (`80–108 ms`).
  - **Phase 5 — All 4 SM8850 Sensors (EPD C-PHY3 `S5KHP9` + C-PHY3 `IMX882`), ISP Denoise, Dual Rear Camera & `xnuloader` 1 h Timeout (`0014`, Hardware-Verified)**:
    - **`xnuloader` recovery window (`othercore.c`, `run.c`)**: Raised `HOST_SILENCE_SECONDS` from `30 s` to `3600 s` and refreshed `host_last_cmd` upon kernel return so post-run log retrieval never races an auto-reboot to Android (verified across 7+ cold boots).
    - **ISP sharpness & grid-noise elimination (`camera_isp.c`, `MiniM2Scaler.cpp`)**: Replaced nearest-neighbor `rot90` scaling in `MiniM2Scaler.cpp` with bilinear interpolation; upgraded `camera_isp.c` to row-cached bilinear cell demosaic + horizontal-neighbor DPC + gain-adaptive LSC cap + edge-preserving 3×3 bilateral NV12 chroma NR (host `camera_isp_test` 4/4 PASS).
    - **~7× faster I2C init & `camsensor.py` C-PHY fixes (`camera_sm8850.c`, `camsensor.py`)**: Implemented 400 kHz bit-bang + consecutive-register burst writes + 16-bit register writes (`OV50M40` `2850 → 403 ms`, `OV32D40` `520 → 80 ms`, `IMX882` `80 ms`, `S5KHP9` `1210 ms`); fixed `camsensor.py` `cphy = mw[34]` and `v > 65535` mV scaling.
    - **C-PHY 3-trio bring-up (`S5KHP9` Wide + `IMX882` Tele, Hardware-Verified)**: Reverse-engineered `camera.ko` (`cam_ife_csid_ver2_start`, `data_rate_settings_2_4_0_sh3s`) and `camcc-canoe.ko`:
      1. Powered `CSIPHY1`/`CSIPHY3` `VDD_0P9` (`L3I_E0 @ 920 mV`) and ran `CSID @ 600 MHz`, `TFE0 (PLL3) @ 630 MHz`, `cphy_rx_clk_src @ 480 MHz`.
      2. Configured `sh3s` EQ (`eq14: 0x6c=0x1d, 0x8c=0x30` + `bist_3ph_arr_2_4_0` preamble for 2.956 Gsps `S5KHP9`; `eq25: 0x6c=0x07, 0x8c=0x38` for 2.0 Gsps `IMX882`).
      3. Enabled `CSI2_RX_CFG1` bit 2 (`0x04` full-width VC for PDAF `VC=4`) and **bit 8 (`0x100` EPD mode)** for `S5KHP9` (`0x145`), eliminating `DL0/1/2_EOT_LOST` & `UNBOUNDED_FRAME`.
      4. Implemented 16-bit Samsung `S5KHP9` group-hold exposure/gain/VTS (`cam8850_s5k16_exposure_write`, `gain_unity=32`, `gain_max=2048`).
    - **4-sensor + live AE hardware selftest (`cam8850=7 step=3`)**: **`wide=PASS ultra=PASS front=PASS tele=PASS => ALL_PASS`** (zero `rx_err`, `fsr=0x400`, `all3=1` across all 4 sensors; `S5KHP9` `4080×3072` `stride=5104` `bd=6/6` `ae=1/1`, `OV50M40` `bd=6/6` `ae=1/1`, `OV32D40` `bd=6/6` `ae=1/1`, `IMX882` `4096×3072` `bd=6/6`).
    - **Dual rear camera (`0.5x`/`1x`) + Front wiring (`camera.h`, `camera_sm8850.c`, `camera_device.c`)**: Added ABI-compatible `darwin_superwide` (`slot 2` `OV50M40`), promoted `S5KHP9` (`slot 0`) to `PortTypeBack` (`1x`), added `PortTypeBackSuperWide` (`0x0372`, `N104` `Photo @ 30 fps` + fixed-focus `ModuleActuatorID=0`), and remapped `2.0x` default zoom to `1.0x`.
  - **Phase 6 — Live iOS 26 `Camera.app` Polish: `S5KHP9` QoS + `AK7316` AF, Still Photo Saving, `0.5x`/`1x` Platter & Front Orientation (`0015`, Hardware-Verified)**:
    - **`S5KHP9` smoothness, color & `AK7316` Hall VCM AF (`camera_sm8850.h`, `camera_sm8850.c`, `camera_isp.h`)**: Programmed `CAMNOC_RT RT0` priority QoS (`lut=0x66655554/0x66666666`), raised `camcc_pll3` to `716 MHz`, yielded during long I2C bursts, fixed `S5KHP9` Bayer order to `GBRG` (`2u`) and raised `TUNE_LIGHTS`/`TUNE_CCTS` to `12` (fixing R/B inversion), and brought up the `AK7316` Hall VCM (`0x0c` on `i2c7`, `id=0x1c`, `HAKIOS_CAMERA_FOCUS`, verified contrast-AF sweep & tap-to-focus).
    - **Still photo saving & first-shot reliability (`inject_capture.c`, `camera_device.c`)**: Disabled unsupported hardware still features (ZSL, Deferred, Iris, DeepFusion, DigitalFlash, SIS) and hardware GDC on `FigCaptureSourceConfiguration` & `BWMultiStreamCameraSourceNodeConfiguration`; added `BWUBNode` still pass-through + `-16808` coordinator error swallow; preserved `BufferPool` across incremental `VideoOutputConfigurations` updates (`CropRect`/GDC) to fix first-shot `StillImage: no pool` drops (`4224×2376` rear & `4032×2268` front photos save cleanly).
    - **Dual-Wide `0.5x` / `1x` platter & monotonic zoom dial (`inject_camera_app.c`, `camera_device.c`)**: Hooked `-[CAMZoomControl configureForContinuousZoomWithZoomFactor:zoomPoints:...]` and `configureForSingleCameraPlusToggle...` to upgrade single-`BackWide` 2-point `[1.0, maxF]` configs to 3-point N104 Dual-Wide `[1.0, 2.0, maxF] -> [0.5x, 1x, maxD*0.5]` (expanded mode-0 platter with separate `0.5` / `1x` buttons, bidirectional tap switching between `OV50M40` and `S5KHP9`, monotonic dial, and zero `BackSuperWide` fallback loop).
    - **Front camera upright orientation & selfie-mirrored preview (`camera_sm8850.c`, `inject_capture.c`, `MiniM2Scaler.cpp`)**: Enabled default `cam8850_flip_mask = (1u << 1)` for `OV32D40` (`byron` DT `roll=270°` vs rear `90°`, Bayer-safe 180° rotation in `camera_isp.c`), forwarded `BWPreviewStitcherNode` `setFlipHorizontal:` / `setFlipVertical:` alongside `setRotationDegrees:` to `Preview Scaler`, and fixed swapped `kM2FlagFlipV` (bit 0) / `kM2FlagFlipH` (bit 1) in `MiniM2Scaler.cpp` (verified against `VideoToolbox` `IOSurfaceAccelerator` `Transform` encoding).
    - **Verified on hardware**: Full iOS 26 `Camera.app` flow passes — default `1x` `S5KHP9` with natural color & AF, bidirectional `1x ↔ 0.5x` (`OV50M40`) platter taps & smooth zoom dial, upright + selfie-mirrored Front `OV32D40` preview, and upright rear & front still photo saving to Photos.

## Patch Index (`patches/hakios/`)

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
| `0012-stage6-camera-sm8850.patch` | SM8850 Titan 1080 camera (`OV50M40` + `OV32D40` live RAW10, `/dev/hakios-camera`, `camsensor.py`) |
| `0013-stage6b-camera-color-aspect-m2scaler.patch` | iOS 26.6.2 `Camera.app` hooks, V6.1.4 CCM/LSC + `BGGR` fix, `AppleM2ScalerCSCDriver`, aspect `FinalCropRect` & stall recovery |
| `0014-stage6c-cphy3-all4-cameras-isp-denoise-xnuloader-timeout.patch` | All 4 SM8850 cameras (EPD C-PHY3 `S5KHP9` + `IMX882`), 7× I2C burst, dual rear `0.5x`/`1x` + Front, bilinear/DPC/Chroma-NR ISP & 1 h `xnuloader` timeout |
| `0015-stage6d-s5khp9-af-qos-still-photo-dual-zoom-front-orientation.patch` | `S5KHP9` QoS/`GBRG` + `AK7316` VCM AF, `BWUBNode` still capture & `BufferPool` merge, `0.5x`/`1x` Dual-Wide platter, Front `OV32D40` upright orientation & `MiniM2Scaler` flip-bit fix |
