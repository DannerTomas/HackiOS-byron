# Xiaomi 17 Max (`byron`) hardware notes

Sanitized, model-level notes. **No unit-specific identifiers are recorded here.**
The serial number, Wi-Fi/Bluetooth MAC, IMEI/MEID, panel cell ID, OLED write
protection data, exact build fingerprint and the live device tree stay in the
gitignored `device-dump/` directory.

## Device

| | |
| --- | --- |
| Model | Xiaomi 17 Max, `2605EPN8EC` |
| Codename | `byron` |
| SoC | Qualcomm SM8850 "Canoe" (Snapdragon 8 Elite Gen 5) |
| CPU | 8 Oryon cores: 6× Oryon-M + 2× Oryon-L Prime |
| GPU | Adreno 840v2, chip ID `0x44050a01`, Gen8.2.1 |
| RAM / storage | 16 GB LPDDR5X / 512 GB UFS 4.1 (model variant) |
| Android | Android 17 / HyperOS 4 |
| Boot | A/B, current slot `b`, boot header v4, 4096-byte pages |

## Display

| | |
| --- | --- |
| Panel node | `qcom,mdss_dsi_byron_42_0d_0a_dsc_cmd` |
| Native mode | 1200 × 2608, 120 Hz, DSC command mode |
| DSI | controller 0 (`0x09ac0000`), PHY 0, 4-lane |
| Panel reset | TLMM GPIO 98 |
| TE | TLMM GPIO 86 |
| ESD | TLMM GPIO 97 |
| Brightness | DCS `0x51`, max level `0x3fff` |
| Splash / framebuffer | `0xFC800000` + `0x02B00000` |

The running Android mode was 1200 × 2608 at 120 Hz. The UEFI/loader should be
checked against the actual GOP framebuffer because the bootloader may report a
different stride.

## Touch

| | |
| --- | --- |
| Controller | Synaptics S3910P, `synaptics,tcm-spi` |
| Bus | QUPv3 wrapper 4 SE0 SPI, `spi@1a80000`, GPI DMA `0x1a00000` |
| SPI pins | TLMM 48 (MISO), 49 (MOSI), 50 (CLK), 51 (CS) |
| IRQ | TLMM GPIO 158 |
| Reset | TLMM GPIO 66 |
| AVDD enable | TLMM GPIO 117 |
| Coordinates | 1200 × 2608 |
| Sensor | 18 RX × 39 TX |

## Wireless

| | |
| --- | --- |
| Wi-Fi | Qualcomm WCN7860 "Peach v2", `qcom,cnss-peach@b0000000`, PCI ID `0x110e` |
| Wi-Fi GPIOs | enable 16, sw-ctrl 18/19, SOL 204/205 |
| Bluetooth | WCN7860 "Ganges", QUP3 SE5 UART `0x1994000`, wrapper `0x19c0000` |
| BT pins | TLMM 24 (CTS), 25 (RTS), 26 (TX), 27 (RX) |
| BT enable | PMH0104 GPIO 5, sw-ctrl TLMM 18 |

## Power, audio, camera

| | |
| --- | --- |
| Fuel gauge | TI BQ27Z561 at I²C `0x55` |
| Charger | SC8585 at I²C `0x6e` |
| PMIC | PMK8850 (RTC at `0x6100`), PMH0110/PMH0104, PM8010 |
| Haptics | PMIH010x HV haptics on SPMI bus 1, `vmax` 2150 mV, LRA 5555 µs |
| Audio | WCD939x codec (reset GPIO 161), CS35L43 speaker amplifiers |
| Modem | SM8850 modem PAS at `0x04080000` ("Canoe") |
| USB | DWC3 at `0xa600000` |
| UFS | `ufshc@1d84000` |
| Cameras | S5KHP9 wide (200 MP), OV50M ultra, IMX882 tele, OV32D40 front |

## Partition sizes (model-level)

| Partition | Size |
| --- | --- |
| `boot_a` / `boot_b` | 96 MiB each |
| `vendor_boot_a` / `_b` | 96 MiB each |
| `init_boot_a` / `_b` | 8 MiB each |
| `dtbo_a` / `_b` | 32 MiB each |
| `super` | ~13.5 GiB |
| `metadata` | 64 MiB |
| `vbmeta_a` / `_b` | 128 KiB each |
| `efisp` | 3 MiB |
| `modem_a` / `_b` | 160 MiB each |
| `bluetooth_a` / `_b` | 8 MiB each |

## UEFI memory map

The Mu-Silicium package uses `KaanapaliPkg` (SM8850) with the SM8850 FD layout
shared with `pudding`/`infiniti`:

| Region | Base | Size |
| --- | --- | --- |
| UEFI FD | `0xC6900000` | `0x00300000` |
| DXE Heap | `0xB00F0000` | `0x131A0000` |
| UEFI Kernel window | `0xC7800000` | `0x10000000` |
| BootShim payload | `0xF0000000` | `0x03800000` |
| Display (`Display_Reserved`) | `0xFC800000` | `0x02B00000` |
| Hypervisor extended heap | `0xC3DD0000` | `0x00A30000` |
| Trust UI VM | `0xF3800000` | `0x05000000` |
| OEM VM | `0xF8800000` | `0x03800000` |

`validate_memory_map.py` and `check_reserved_ranges.py` verify that all
byron live `reserved-memory` ranges stay reserved (`0 faults`).

## What is not here

The live FDT/DTS, `getprop`/`cmdline` dumps, boot/vendor_boot/init_boot images,
modem/bluetooth images, panel calibration files and all vendor firmware are
kept under `device-dump/` and are gitignored. They are needed for a local build
but are not part of the repository.
