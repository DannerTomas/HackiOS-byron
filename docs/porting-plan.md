# Byron porting plan

First milestone: **RAM-only UEFI + loader boot**. Nothing is written to the
phone. Only after that works do we build the kernel and the Darwin image.

## 0. Environment

The Windows machine has `Microsoft-Windows-Subsystem-Linux` and
`VirtualMachinePlatform` enabled by DISM (exit code 3010: **reboot pending**).
After the reboot:

```powershell
wsl --install -d Ubuntu-24.04 --no-launch
wsl -d Ubuntu-24.04 -u root
```

Inside Ubuntu 24.04, install the build dependencies:

```sh
apt-get update
apt-get install -y build-essential git curl python3 python3-venv python3-pip \
  clang lld llvm clang-19 lld-19 llvm-19 \
  flex bison m4 autoconf automake gawk perl xz-utils \
  device-tree-compiler nasm acpica-tools uuid-dev libfuse3-dev \
  qemu-system-arm qemu-efi-aarch64 qemu-user shellcheck zlib1g-dev libssl-dev \
  7zip python3-cryptography
```

`clang-19` / `lld-19` / `llvm-19` are needed because XNU 12377 uses
`__builtin_clzg` / `__builtin_ctzg`; use `/usr/lib/llvm-19/bin` (or 20) as
`XNU_CLANG_DIR` if the system clang is older.

theos + SDK:

```sh
export THEOS=/root/theos
git clone --recursive https://github.com/theos/theos.git "$THEOS"
git clone --depth 1 --filter=blob:none --sparse https://github.com/theos/sdks
git -C sdks sparse-checkout set iPhoneOS16.5.sdk
# theos' Linux toolchain: follow theos.dev/docs/installation-linux
```

The HakiOS tree is the build base. Keep it in the gitignored `upstream/`
directory:

```sh
cd /mnt/d/AI/hackios-17max/upstream
git clone --depth 1 https://github.com/SiLeDeAnSha/hakios-xnu-kernel-pudding.git hakios-pudding
```

Only `byron` is a board package in that checkout; move the reference `pudding`
package out of `arch/arm64/boot/dts/` so the loader has one framebuffer
identity:

```sh
mv hakios-pudding/arch/arm64/boot/dts/pudding /tmp/pudding-package
cp -r /mnt/d/AI/hackios-17max/device/hakios/byron hakios-pudding/arch/arm64/boot/dts/byron
python3 hakios-pudding/tools/boards.py check
```

## 1. UEFI

Build the byron Mu-Silicium package on Ubuntu. The package source is in
`device/uefi/byron`; the phone's own DTB is private and must be supplied
locally (never committed):

```sh
mkdir -p /root/work && cd /root/work
git clone --recursive --depth 1 https://github.com/Project-Silicium/Mu-Silicium.git
cp -r /mnt/d/AI/hackios-17max/device/uefi/byron/Platforms/Xiaomi/byronPkg Mu-Silicium/Platforms/Xiaomi/byronPkg
cp /mnt/d/AI/hackios-17max/device/uefi/byron/Resources/Configs/byron.toml Mu-Silicium/Resources/Configs/byron.toml
mkdir -p Mu-Silicium/Resources/DTBs
cp /mnt/d/AI/hackios-17max/device-dump/byron_live.dtb Mu-Silicium/Resources/DTBs/byron.dtb

# Mu-Silicium's nasm shim, as its CI does
D=Mu-Silicium/Mu_Basecore/BaseTools/Bin/mu_nasm_extdep
mkdir -p "$D/Linux-x86-64"
echo 'version: 20016.1.1' > "$D/extdep_state.yaml"
ln -sf /usr/bin/nasm /usr/bin/ndisasm "$D/Linux-x86-64/" 2>/dev/null || true

python3 -m venv venv
venv/bin/pip install -r Mu-Silicium/pip-requirements.txt
cd Mu-Silicium
source ../venv/bin/activate
# Patch local byron SM8850 vendor DXEs (UFSDxe Hibern8/Sleep wake, TzDxeLA
# LoadSecureAppsDone, UsbConfigDxe USB0 SMMU detach skip, ButtonsDxe Enter map)
python3 /mnt/d/AI/hackios-17max/tools/patch_byron_dxe.py \
  --binaries-dir /root/work/Mu-Silicium-hakios/Binaries/byron
python3 build_uefi.py -d byron -r DEBUG
python3 build_uefi.py -d byron -r RELEASE

# BootShim for the same FD base/size (byron uses FD_BASE=0xA7100000).
cd BootShim
make FD_BASE=0xA7100000 FD_SIZE=0x300000 REQUIRES_KERNEL_HEADER=1 PAYLOAD_BASE=0xF0000000
# -> BootShim.elf / BootShim.bin (or BootShim-screen.bin for early screen log)
```

Expected output:

```
Build/byronPkg/RELEASE_CLANGPDB/FV/SILICIUM_UEFI.fd   (0x300000 bytes)
BootShim/BootShim.bin                                  (the FD loader shim)
```

The build also needs a `BootShim.bin` for the same FD base. It is produced by
Mu-Silicium's BootShim build; place it next to the FD. The HakiOS loader is
built with its default `PAYLOAD_BASE=0xF0000000`, which matches the BootShim.

Place the three UEFI files where `mkboot.py` finds them:

```sh
mkdir -p hakios-pudding/firmware/byron/uefi
cp /root/work/Mu-Silicium/Build/byronPkg/RELEASE_CLANGPDB/FV/SILICIUM_UEFI.fd \
   hakios-pudding/firmware/byron/uefi/
cp /root/work/Mu-Silicium/BootShim/BootShim.bin \
   hakios-pudding/firmware/byron/uefi/
cp /mnt/d/AI/hackios-17max/device-dump/byron_live.dtb \
   hakios-pudding/firmware/byron/uefi/device-tree.dtb
```

## 2. Loader

For the UEFI-only test the loader can use a placeholder identity; it does not
need the IPSW yet:

```sh
cd hakios-pudding
# Stage 1 RAM-only bringup: keep logstore in RAM (zero writes to UFS logdump)
LOADER_CFLAGS="-DLOADER_NO_LOGDUMP_WRITE" arch/arm64/boot/build.sh
python3 arch/arm64/boot/mkpayload.py --usb -o byron-usb.payload \
  loader.efi=arch/arm64/boot/loader.efi
python3 /mnt/d/AI/hackios-17max/tools/pack_byron_boot.py \
  --shim /mnt/d/AI/hackios-17max/device-dump/build/uefi/BootShim-screen.bin \
  --fd /mnt/d/AI/hackios-17max/device-dump/build/uefi/SILICIUM_UEFI-debug.fd \
  --dtb /mnt/d/AI/hackios-17max/device-dump/build/uefi/device-tree.dtb \
  --payload byron-usb.payload \
  -o byron-usb-hakios.img
```

`byron-usb.img` contains `BootShim + SILICIUM_UEFI.fd + loader`; it is an
Android boot image with byron's `header-version` (4). If the ABL rejects it,
change `header-version` to `0` in `device/hakios/byron/board.dts` and repack.

## 3. First boot (no writes) — VERIFIED

From Windows, with the phone in Android and USB debugging authorised:

```powershell
adb reboot bootloader
fastboot devices
fastboot boot D:\AI\hackios-17max\device-dump\build\uefi\byron-usb-hakios.img
```

Verified on real Xiaomi 17 Max (`byron`, SM8850) hardware (strictly RAM-only, zero writes to phone storage):
- SEC `PlatformSecLib` runs `ArmSmmuDetach` (preserving all 11 `NAMEDNODE_Display` MDP stream IDs while clearing stale ABL SMRGs such as UFS `0x60` and USB0 `0x40` to avoid SMMUv2 `MULTI-HIT` DMA faults).
- Full DXE bringup passes `UFSDxe.patched.efi`, `TzDxeLA.patched.efi`, `SpmiGuardDxe`, `QcomChargerDxeLA`, `UsbConfigDxe.patched.efi`, `ButtonsDxe.patched.efi`, `SimpleFbDxe` (1200×2608 @ `0xFC800000`), and `SmBiosTableDxe` (using `SmBiosTableLibNull` because SM8850 `DDRInfoDxe` rev `0x80000` shifts vtable slots vs rev `0x70000` `EFIDDRGetConfig.h`).
- BDS chains into `XnuLoader` -> `HakiOS loader.efi` (`XNULOADER v3 | UEFI recovery`), disables the watchdog (`enable=0`), and enumerates USB fastboot (`xnuloader`, `VID_18D1&PID_D00D`).
- `fastboot -s xnuloader get_staged log.txt` downloads the live loader log over USB cleanly.

Nothing is written to storage; a reboot returns to Android.

## 4. Kernel (after the loader works) — VERIFIED

Built on Ubuntu 24.04 (WSL2) with LLVM 20 (`XNU_CLANG_DIR=/usr/lib/llvm-20/bin`,
`TOOLCHAIN=llvm`, `DARWIN_SDK=/root/theos/sdks/iPhoneOS16.5.sdk`):

```sh
cd /root/work/hakios-pudding
XNU_CLANG_DIR=/usr/lib/llvm-20/bin TOOLCHAIN=llvm DARWIN_SDK=/root/theos/sdks/iPhoneOS16.5.sdk \
  ./kernel/build.sh
./tools/qemu-root.sh /tmp/byron-test-root.img
python3 arch/arm64/boot/mkpayload.py -o byron-kernel-stage2-smp.payload \
  kernel=/root/work/xnu-12377-hakios/BUILD/obj/mach.development.bcm2837 \
  ramdisk=/tmp/byron-test-root.img \
  --cmdline "bootcpu=1 cpus=7 rd=md0 loader_return_after=15 buttons=1 touchscreen=1 scmi_perf=2 ddr=2"
```

Verified on real Xiaomi 17 Max (`byron`, SM8850) hardware over USB `xnuloader`
(`fastboot -s xnuloader stage ...` + `oem run`, strictly RAM-only, zero writes):
- **XNU `12377.121.6`** booted all **7/7 SMP cores** (`5x Oryon-M + 2x Oryon-L Prime`, core 0 kept by `xnuloader`), `7935 MB` physical window (`0x8C0000000`), GICv3 + virtual timer PPI 27, MAC/AMFI/Sandbox, DLIL/Skywalk self-tests.
- **APFS ramdisk (`rd=md0`)** mounted and executed **PID 1 `/sbin/launchd`** cleanly.
- **Verified hardware drivers**:
  - `display-scan` / `MiniIOMobileFramebuffer`: 1200×2608 (`4800 B/row`), 8239 µs (~121.4 Hz) refresh, 5161 µs readout (`1979 ns`/line).
  - `scmi-perf`: SCMI 4.0, Domain 0 → level 27 (3.63 GHz sustained), Domain 1 fastchannel → level 28 (4.40+ GHz).
  - `ddr-rpmh`: bandwidth vote `16383` on `MC0`/`SH0` (restored to `1024` on exit).
  - `buttons-pmic` & `rtc`: SPMI PMIC Arbiter v8 (`0x80000001`), PMK8850 PON Gen3 (channel 465) + TLMM GPIO 101 (628 reads, 10 µs avg, 0 failed), PMK8850 RTC (channel 78).
  - `touch-synaptics-tcm`: RPMh `L4I_E0` (1800 mV), SMMU SMR 5/6 (`0x536`/`0x523`), QUPv3 wrapper 4 SE0 SPI via GPII 1 (9.6 MHz) → `TouchComm v1 S3910` (`1200×2608`, `18×39` image, `0xc0` report live).
- Cleanly returned to `xnuloader` (`result: returned 31106 0`) after 15 s with zero panics.

## 5. Darwin / iOS 26.6.2 (`23G90`) & Adreno 840v2 GPU — VERIFIED (RAM-only)

Target: **iOS 26.6.2 (`23G90`, `iPhone12,1` IPSW)**, arm64e (PAC-stripped via
`pacstrip`, corecrypto HMAC patched via `fips26.py`, identity blob extracted
from `DeviceTree.n104ap.im4p`). Strictly RAM-only, zero writes to phone storage.

### Adreno 840v2 GPU (`adreno_gen8.c`) — Verified L1–L15
- Local vendor firmware placed in `firmware/byron/fw/` (never committed):
  `gen80200_gmu.bin`, `gen80200_sqe.fw`, `gen80200_zap.mbn`.
- Verified on real `byron` hardware with `adreno=15 adreno_return=1`:
  all 15 bringup levels passed in 57 ms (`speed_bin=0xfc`, `slices=7`,
  `chip_id=0x44050a31`, GMU `ver 50030027`, HFI 18 GPU + 4 GMU OPPs ACKed,
  SQE loaded at `0x200000`, PAS 13 ZAP authenticated at `0x9959a000`,
  dynamic SMMU map/unmap & framed fences passed, clean `slumber ACKED` + CX collapse).

### iOS 26.6.2 (`23G90`) Bringup Fixes & Real-Hardware Result
Two build-script fixes were required for `23G90` + `TOOLCHAIN=llvm` on Linux:
1. **Static `stage0`/`init` linking (`darwin/userland/root26-darwin.sh`)**:
   When linking with `TOOLCHAIN=llvm`, `ld64.lld` ignores `-static` and emits a
   `DYLDLINK` executable with `LC_LOAD_DYLINKER /usr/lib/dyld`, causing PID 1
   `stage0` to abort before `/hakios` is mounted. Passing `--ld-path=$DARWIN_LD`
   (Theos `ld64`) produces true static `LC_UNIXTHREAD` (`flags:<NOUNDEFS>`)
   binaries for `stage0`, `init`, `child`, and `var_store`.
2. **`dyld` fallback cache path (`darwin/tools/mkimage26.py`)**:
   In iOS 26.6.2 (`23G90`), when `libignition` fails to find a Preboot APFS
   volume on a RAM-disk root (`ignite() returned 25`), `dyld`'s `CacheFinder`
   falls back directly to `/System/Library/Caches/com.apple.dyld/`. Symlinking
   `/System/Library/Caches/com.apple.dyld -> /System/Cryptexes/OS/System/Library/Caches/com.apple.dyld`
   allows `launchd.darwin` and all child processes to map the `pacstrip`-ped
   shared cache immediately.

Verified locally in QEMU (`ramfb`, 0 crashes, FIPSPOST 23/23, `backboardd` +
`SpringBoard` alive) and then on real Xiaomi 17 Max (`byron`):
- USB 3.0 Super-Speed staged `system26-prune.apfs` (3.6 GiB) in **17.1 s** (~215 MB/s).
- Full iOS 26.6.2 booted to **SpringBoard Home Screen & App Library** with
  `4,971+` framebuffer swaps at `1200×2608 @ 120 Hz`, working Synaptics S3910P
  touch and physical buttons, and clean return to `xnuloader` with zero panics.

### Stage 4 — Adreno 840v2 (`0x44050a31`) Hardware Metal & Liquid Glass — VERIFIED
- Built **Mesa 26.2.5** (`components/metal/tools/mk-mesa26-linux.sh` after fixing
  a malformed context/added line at hunk `fd6_emit.cc` lines 728/748 of
  `components/metal/tools/mesa26/darwin.patch`) → `libhakios-air.dylib` (13 MB,
  arm64e chained fixups, 51 `rwa_*` functions, with A8xx CCU/cache barriers,
  `FLUSH_PER_OVERLAP_AND_OVERWRITE`, and `pixlodenable`).
- Built **`metal_driver.m` + `drawable.m`** (`components/metal/tools/mk-metal-linux.sh`)
  → `HakiosMetal.bundle/HakiosMetal` (304 KB, loads `/hakios/lib/libhakios-air.dylib`
  over `HakiosGPU` instead of the A6xx-only `components/metal/plugin/` driver).
- Booted with **`RELEASE` UEFI** (`byron-usb-hakios-release.img`, eliminating
  `DwcGetNextEvent` debug prints on the framebuffer) and `loader_return_after=0`:
  - **Liquid Glass rendering verified working** on real Xiaomi 17 Max (`byron`).
  - Up to `9,461` Adreno 840v2 hardware GPU submissions / 5 s (`180 µs` avg GPU
    work per submission), `21,370+` framebuffer swaps @ 120 Hz, `0` `backboardd`
    or `SpringBoard` crashes over a 6-minute interactive session.
- **Stage 5 (Offline Adaptation Complete — Ready for Hardware Verification)**:
  - **Priority 1 — Overheating & Scheduling Root Causes Found & Fixed**:
    1. **`scmi_perf=2` → `scmi_perf=3` (`device/hakios/byron/board.dts`)**:
       Stage 4 ran with `scmi_perf=2`, which permanently pinned Domain 0 (Oryon-M)
       to level 27 (`3.63 GHz`) and Domain 1 (Oryon-L Prime) to level 28 (`4.61 GHz`
       overdrive) with **no** dynamic governor, **no** PSCI 1.1 core retention
       (`psci_idle_enable()` only runs under `scmi_perf=3`), and **no** TSENS v2
       thermal throttling. Verified against `byron`'s live FDT that SM8850 PSCI
       `CPU_SUSPEND(0x4)` retention (`560 µs` / `686 µs` residency) and TSENS v2
       blocks (`tsens1@c22a000` 12 sensors, `tsens3@c22c000` 4 sensors,
       `tsens5@c22e000` 11 GPU + 1 DDR) match `scmi_perf.c` 100%.
    2. **MPIDR CPU-to-Domain & TSENS Mapping Bug (`patches/hakios-pudding/0001-scmi-perf-mpidr-topology.patch`)**:
       `scmi_perf.c` hardcoded `dom_first={0,6}, dom_cnt={6,2}` (`c < 6` = little,
       `c >= 6` = big), whereas `xnuloader` (`run.c`) orders logical CPUs as boot
       core `cpu 0` (`MPIDR 0x000`, Oryon-M), then prime cores `cpu 1..2`
       (`0x10000`, `0x10100`, Oryon-L Prime), then remaining Oryon-M cores
       `cpu 3..7` (`0x100..0x500`). Patched `scmi_gov_thread()` to derive every
       CPU's SCMI domain (`(phys_id >> 16) & 0xff`) and in-cluster TSENS pair
       (`(phys_id >> 8) & 0xff`) dynamically from `ml_topology_info_t`.
    3. **Removed `metal_profile=1`** from default `byron/board.dts` `bootargs` to
       eliminate per-pipeline debug logging overhead.
  - **Priority 2 — Offline Stage 5 Peripheral Audit (Reuse Existing Drivers)**:
    - **Hardware Backlight (`backlight.c`)**: Verified `panel-byron-node.txt`
      (`dsi_cmd_mode`, `bl_ctrl_dcs`, `min=7`, `max=0x3fff`, `inverted-dbv` 2-byte
      MSB-first) and `soc.dtsi` `gcc`/`dispcc`/`dsi0` (`0x9ac0000`, already proven
      by `display-scan`); updated `byron/board.dts` `backlight { }` from `soft`
      to `type = "dcs"; panel-mode = "command";`.
    - **HV-Haptics (`haptic_qcom.c`)**: Verified `byron/board.dts` `haptic-hv { }`
      matches live DT (`qcom,hv-haptics@f000` on SPMI bus 1 slave 7, `vmax=2150 mV`,
      `lra-period=5555 µs`, `lra-f0=170`). Ready for `haptic=1` → `haptic=5`.
    - **Bluetooth (`bt_uart.c` + `bluetool`)**: Verified all 7 WCN786x regulators,
      `bt_en` (`0x98c`), `sw-ctrl` (GPIO 18), `rf-clock` (`C1A_E0`), and `hsuart0`
      (`0x1994000`) match live DT 100%. Added arm64e `/hakios/bin/bluetool` build
      to `root26-darwin.sh` (`patches/hakios-pudding/0002-ios26-linux-build-and-bluetool.patch`)
      and staged local `gngbtfw20.{mbn,tlv}` + `gngbtnv20.*` into `root26-darwin.apfs`.
    - **ADSP + Real Battery (`adsp.c` + `BoardBattery.cpp`)**: Verified dual-image
      SM8850 PAS regions (`0xa1380000` 512 KB DTB PAS `0x24` + `0xa1400000` 85.5 MB
      ADSP PAS 1) and `smp2p-adsp` (`<443 429>`) match live DT 100%. Staged local
      `adsp.{mdt,b*}` + `adsp_dtb.{mdt,b*}` into `root26-darwin.apfs` (38.30 MiB;
      full payload 55.62 MiB < 63 MiB `xnuloader` limit) to feed real battery SOC
      to `powerd` (`HakiosBattery`) and prevent SpringBoard's 6-minute low-battery shutdown.
    - **Speakers (Hardware Difference Identified)**: Live DT + ODM firmware prove
      `byron` uses dual **NXP TFA98xx** (`tfa98xx_1@34`, `tfa98xx_2@35` on
      `i2c13@1980000`, `reset-gpio = GPIO 10`, `irq-gpio = GPIO 11`, `tfa98xx.cnt`),
      **not** Cirrus Logic CS35L43 (`pudding`). Removed `speaker-cs35l43` from
      `byron/board.dts` `features` to prevent probing wrong I²C addresses.
    - **PCIe0 Wi-Fi (`pcie_qcom.c`)**: Verified WCN7860 Peach (`17cb:110e`),
      `wlan-en` (GPIO 16), `sw-ctrl` (GPIO 18/19), `perst-gpio` (GPIO 102), and
      all 8 rails match `pcie_qcom.c`; ready for `pcie_wifi=1` read-only survey.
  - **Offline Build & QEMU Verification**:
    - Rebuilt `mach.development.bcm2837` (17.32 MiB, `__TEXT @ 0xfffffff007004000`)
      and `root26-darwin.apfs` (38.30 MiB, 89 local fw files + `HakiosMetal.bundle`
      + `/hakios/bin/bluetool`), passed `tools/boards.py check` and 4-core QEMU
      boot-to-shell smoke test (14 s, 0 panics).
    - Packed 3 stepped RAM payloads (55.62 MiB each, 7.38 MiB under `PAYLOAD_MAX_SIZE`):
      1. `byron-ios26-stage5-cool.payload` — cooling-first (`scmi_perf=3`, MPIDR fix)
      2. `byron-ios26-stage5-probes.payload` — read-only probes (`backlight=1 haptic=1 bt=1 pcie_wifi=1`)
      3. `byron-ios26-stage5-full.payload` — full Stage 5 (`scmi_perf=3 backlight=2 haptic=5 bt=2 adsp=1`)

## Privacy

- `device-dump/` is ignored and contains the live DTB, serial/MAC-bearing
  dumps, panel calibration and firmware.
- `upstream/` and `notes/` are ignored.
- Run `python3 scripts/check-privacy.py` before every commit; the local
  pre-commit hook does it automatically.
- Never `git add -f` anything from `device-dump/`.
