# Xiaomi 17 Max (`byron`)

| | |
| --- | --- |
| Device | Xiaomi 17 Max (`byron`, `2605EPN8EC`, 16 GB RAM / 512 GB) |
| SoC | Qualcomm Snapdragon 8 Elite Gen 5 (`SM8850` / `canoe`); `soc.dtsi` |
| GPU | Adreno 840v2 (`0x44050a01`, Gen8.2.1), firmware `gen80200_*` |
| Display | 1200x2608, 120 Hz, DSC command mode, `qcom,mdss_dsi_byron_42_0d_0a_dsc_cmd` |
| Touch | Synaptics S3910P (`synaptics,tcm-spi`), QUP4 SE0 SPI, IRQ 158, reset 66 |
| Wi-Fi | Qualcomm WCN7860 Peach v2 (`qcom,cnss-peach@b0000000`, PCI ID `0x110e`) |
| Bluetooth | Qualcomm WCN7860 ("Ganges"), QUP3 SE5 UART @ `0x1994000` |
| Power | BQ27Z561 fuel gauge, SC8585 charger, PMK8850 RTC, PMIH010x HV haptics |
| Audio | WCD939x codec, CS35L43 speaker amplifiers |
| Camera | S5KHP9 wide (200 MP), OV50M ultra, IMX882 tele, OV32D40 front |

## State

Nothing has been booted on this board yet. The package was written on 2026-12-14 from
`byron`'s live FDT and stock Android 17 / HyperOS 4 images. The SoC layer is shared with
`pudding` (Xiaomi 17); the board-specific values below were checked against byron's own tree.

| Subsystem | State | Notes |
| --- | --- | --- |
| Board description | written | `board.dts` + `soc.dtsi`; `tools/boards.py check` passes |
| UEFI | KaanapaliPkg / SimpleFbDxe | SM8850 `KaanapaliPkg` + `infiniti` Qualcomm drivers, FD `0xC6900000` / `0x300000`, BootShim payload `0xF0000000` |
| Loader | not built | HakiOS default `PAYLOAD_BASE=0xF0000000` |
| Kernel | not built | HakiOS `kernel/build.sh` on Linux, clang 20 + theos/ld64 |
| Display | untested | start with `backlight { type = "soft"; }` and the UEFI framebuffer |
| Touch | untested | Synaptics S3910P, 1200x2608, 18x39 sensor |
| Wi-Fi | untested | WCN7860 Peach v2; firmware from `modem_b` `image/peach/` |
| Bluetooth | untested | `gngbtfw20.tlv` + `gngbtnv20.bin` from `bluetooth_b` |
| GPU | untested | Adreno 840v2; `gen80200_zap.mbn` / `aqe` / `gmu` / `sqe` |
| Audio / camera / modem | off | boot arguments keep them off until the first boot |

## Differences from `pudding`

| Item | pudding | byron |
| --- | --- | --- |
| Panel | 1220x2656 | 1200x2608 |
| Panel node | `qcom,mdss_dsi_p3_42_02_0a_mp_dsc_vhm` | `qcom,mdss_dsi_byron_42_0d_0a_dsc_cmd` |
| Touch sensor | 1220x2656, 16x35 | 1200x2608, 18x39 |
| Haptics | 1250 mV, 5714 us | 2150 mV, 5555 us |
| GPU firmware | `gen80400_*` | `gen80200_*` |
| Fastboot product | `pudding` | `byron` |

The touch SPI pins (48-51), IRQ 158, reset 66, AVDD GPIO 117, Bluetooth UART pins (24-27),
codec reset GPIO 161, GIC/UFS/SMMU/TSENS addresses and the 8-core topology are identical to
pudding and were confirmed in byron's live FDT.

## Inputs from the phone

Place these beside the workspace (Git ignores them):

```
firmware/byron/uefi/SILICIUM_UEFI.fd
firmware/byron/uefi/BootShim.bin
firmware/byron/uefi/device-tree.dtb
firmware/byron/<wi-fi MAC file, private>
firmware/byron/identity.bin
fw-gpu/            gen80200_{zap.mbn,aqe.fw,gmu.bin,sqe.fw}
fw-wifi/           amss20.bin, regdb.bin, bd_p11u.elf, phy_ucode20.elf
fw-bt/             gngbtfw20.tlv, gngbtnv20.bin, gngbtfw20.ver
fw-adsp/           adsp.mbn, adsp_dtb.mbn (from modem_b image/)
```

`byron`'s stock images are in `device-dump/images/` in the porting workspace, and the parsed
device trees are in `device-dump/*.dts`.

## Next steps

1. `tools/boards.py check` and `tools/boards.py status byron`.
2. Build the UEFI from an SM8850 Mu-Silicium base (`myron-uefi`) with byron's DTB and memory map.
3. `fastboot boot` the UEFI/loader only; confirm the framebuffer and the loader's banner.
4. Build the kernel with all features off, then enable buttons/touch/display one at a time.
5. Only after a RAM-only boot works, consider the dual-boot partition layout.

