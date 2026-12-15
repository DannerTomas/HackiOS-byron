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

## 5. Darwin / iOS 26.6.2

Target: **iOS 26.6.2 (23G90)**, arm64e, iPhone 17-series identity, matching the
K90 reference port. The IPSW is downloaded from Apple and unpacked locally; the
identity comes from the IPSW's `DeviceTree.bin`, not from a physical iPhone.
The userland image and injection libraries are built from the HakiOS
`darwin/userland` scripts; the kernel is the same `xnu-12377` base.

Do this only after the kernel reaches launchd with the display and touch.

## Privacy

- `device-dump/` is ignored and contains the live DTB, serial/MAC-bearing
  dumps, panel calibration and firmware.
- `upstream/` and `notes/` are ignored.
- Run `python3 scripts/check-privacy.py` before every commit; the local
  pre-commit hook does it automatically.
- Never `git add -f` anything from `device-dump/`.
