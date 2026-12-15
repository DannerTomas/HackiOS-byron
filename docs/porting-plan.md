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

## 4. Kernel (after the loader works)

```sh
cd hakios-pudding
XNU_CLANG_DIR=/usr/lib/llvm-19/bin DARWIN_SDK=/root/theos/sdks/iPhoneOS16.5.sdk \
  kernel/build.sh
```

The byron board package keeps every subsystem off except buttons and touch in
`boot { bootargs }`; enable one feature at a time and follow
`Documentation/porting.md` step 5. `backlight { type = "soft"; }` is deliberate
until the `canoe` gcc/dispcc offsets are filled in.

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
