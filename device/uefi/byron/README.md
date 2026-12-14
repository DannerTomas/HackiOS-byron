# byron-uefi

Mu-Silicium platform package for the **Xiaomi 17 Max** (`byron`, SM8850 "Canoe",
model `2605EPN8EC`). This is a device package only: it is overlaid onto a
[Project Mu / Mu-Silicium](https://github.com/Project-Silicium/Mu-Silicium)
checkout and built there.

The package targets `KaanapaliPkg` (SM8850 / Canoe) using `Binaries/byron`
SM8850 DXE drivers and `SimpleFbDxe` on the bootloader's framebuffer, plus
`KernelInterruptBridgeDxe` to route Qualcomm `EFI_KERNEL_PROTOCOL->Interrupt`
calls through `ArmGicDxe`. The device tree is byron's own live FDT, and the
SMBIOS identity, display size (`1200x2608`), and memory map match `byron`.

## Layout

| Path | Contents |
| --- | --- |
| `Platforms/Xiaomi/byronPkg/` | `DeviceBuild.py`, `byron.dsc` / `.fdf` / `.dec`, driver include lists, `MemoryMapLib`, `ConfigurationMapLib` |
| `Resources/Configs/byron.toml` | FD base/size (`0xA7100000` + `0x300000`), boot-image header v0 |
| `Resources/DTBs/byron.dtb` | byron's live merged device tree (local only; **not committed**) |
| `validate_memory_map.py` | offline check of the memory descriptors |

## Memory map

The map reserves:

- `Display_Reserved` at `0xFC800000` + `0x02B00000` (byron's `splash_region`);
- `HYPERVISOR_EXTENDED_` at `0xC3DD0000` + `0x00A30000`;
- `TRUST_UI_VM_REGION` `0xF3800000` + `0x05000000`, `OEM_VM_REGION`
  `0xF8800000` + `0x03800000`;
- `UEFI_FD` at `0xA7100000` + `0x00300000` (with stock XBL retained at `0xC6800000`..`0xC7800000`);
- `DXE_Heap` at `0xB8000000` + `0x0BDD0000`;
- the BootShim payload at `0xF0000000` + `0x03800000`.

`validate_memory_map.py` and `check_reserved_ranges.py` verify that there are
no `AddMem` overlaps and **0 uncovered** live `reserved-memory` ranges.

## Build

On Ubuntu 24.04 / WSL2:

```sh
sudo apt-get install -y git build-essential uuid-dev nasm acpica-tools \
  python3 python3-venv python3-pip clang lld llvm gcc-aarch64-linux-gnu libfuse3-dev
git clone --recursive --depth 1 https://github.com/Project-Silicium/Mu-Silicium.git
cp -r Platforms/Xiaomi/byronPkg Mu-Silicium/Platforms/Xiaomi/byronPkg
cp Resources/Configs/byron.toml Mu-Silicium/Resources/Configs/byron.toml
mkdir -p Mu-Silicium/Resources/DTBs
# The DTB is byron's own live FDT, kept outside this repository (private).
cp /path/to/byron_live.dtb Mu-Silicium/Resources/DTBs/byron.dtb

# nasm shim used by the Mu CI
D=Mu-Silicium/Mu_Basecore/BaseTools/Bin/mu_nasm_extdep
mkdir -p "$D/Linux-x86-64"
echo 'version: 20016.1.1' > "$D/extdep_state.yaml"
ln -sf /usr/bin/nasm /usr/bin/ndisasm "$D/Linux-x86-64/" 2>/dev/null || true

python3 -m venv venv
venv/bin/pip install -r Mu-Silicium/pip-requirements.txt
cd Mu-Silicium
source ../venv/bin/activate
python3 build_uefi.py -d byron -r RELEASE

# BootShim for the same FD base/size (clang + lld + llvm-objcopy).
make -C BootShim FD_BASE=0xA7100000 FD_SIZE=0x300000 REQUIRES_KERNEL_HEADER=1 PAYLOAD_BASE=0xF0000000
# Optional screen-log BootShim (-mstrict-align):
make -C BootShim screen FD_BASE=0xA7100000 FD_SIZE=0x300000 REQUIRES_KERNEL_HEADER=1 PAYLOAD_BASE=0xF0000000
```

Output:

```
Mu-Silicium/Build/byronPkg/RELEASE_CLANGPDB/FV/SILICIUM_UEFI.fd   (0x300000 bytes)
Mu-Silicium/BootShim/BootShim.bin
Mu-Silicium/BootShim/BootShim-screen.bin
```

The BootShim and the device tree are also needed by HakiOS' `mkboot.py`; the
HakiOS loader is built with its default `PAYLOAD_BASE=0xF0000000`, matching the
BootShim.

## Status

- Package generated and offline-validated on 2026-12-14 (`0` uncovered `reserved-memory` ranges).
- `Assert ClockTarget.c` (`+429/0`) and early BootShim unaligned screen-log faults resolved; `KernelInterruptBridgeDxe` added to bridge `EFI_KERNEL_PROTOCOL->Interrupt` to `ArmGicDxe`.
- Panel initialization is not redone (the UEFI uses the firmware framebuffer,
  as the myron/songyuan packages do). Byron's stock display mode is 1200x2608.

## Inputs that are not in this repository

`byron.dtb` is byron's own device tree, pulled from the phone. No vendor
firmware, Apple file or built binary is committed. The FD is built locally.

## License

BSD-2-Clause-Patent, following Mu-Silicium. The device tree is the phone's own
data and is not redistributed as part of any release.
