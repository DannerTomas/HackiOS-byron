# 小米 17 Max（`byron`）HakiOS / HackiOS 移植仓库

[English](README.md) | **简体中文**

本仓库用于将 **HakiOS / HackiOS**（Apple XNU 内核 + 基于 IPSW 构建的 Darwin 用户态）移植至 **小米 17 Max**，设备代号 `byron`，型号 `2605EPN8EC`（高通 SM8850 "Canoe"、Adreno 840v2、1200×2608 120 Hz DSC 屏幕）。

移植架构遵循 [HakiOS](https://github.com/oosexgang/hakios-xnu-kernel) 设备包规范，并结合 SM8850 社区移植经验（`infiniti` / `pudding` / `myron`）。早期验证阶段全部采用 **纯内存 `fastboot boot`**，**绝不写入手机任何物理分区**。

## 当前进度

| 阶段 / 项目 | 状态 |
| --- | --- |
| 硬件信息与保留内存核查 | **已完成** — 50/50 保留内存区间全覆盖、0 重叠（详见 [`docs/hardware-byron.md`](docs/hardware-byron.md)） |
| HakiOS 板级设备包（`board.dts`、`soc.dtsi`） | **已完成** — 通过 `tools/boards.py check` 校验 |
| Mu-Silicium UEFI（`byronPkg`）与 DXE 补丁工具 | **已完成** — `DEBUG` 与 `RELEASE` 构建均通过（`tools/patch_byron_dxe.py`、`tools/pack_byron_boot.py`） |
| **Stage 1：纯内存 UEFI + `loader.efi` USB fastboot** | **实机验证通过** — 完整 DXE 初始化 → Project Silicium Logo → `XNULOADER v3 \| UEFI recovery`（`1200×2608 @ 0xFC800000`、`watchdog enable=0`、枚举 `xnuloader` `18D1:D00D` 并通过 `get_staged` 拉取实时日志） |
| **Stage 2：XNU 12377 内核 + 多核 + 板级驱动（纯内存）** | **实机验证通过** — `Darwin Kernel Version 12377.121.6` 通过 `xnuloader` 启动成功（`7/7` SMP 核心在线、`7935 MB` 内存窗口、挂载 APFS ramdisk 并运行 PID 1 `/sbin/launchd`；`display-scan` 121.4 Hz、`scmi-perf` 双集群满频、`ddr-rpmh`、`buttons-pmic` 628/628 零失败、`PMK8850 RTC`、`Synaptics S3910` 触控 SPI 1200×2608 全部实机跑通并干净返回 `xnuloader`） |
| **Stage 3：Adreno 840v2 GPU 与 iOS 26.6.2（`23G90`）用户态（纯内存）** | **实机验证通过** — Adreno 840v2 GPU 15 级 Bringup 一次全通（`chip 0x44050a31`，GMU/HFI/SQE/ZAP PAS 13/DCVS 160–1200 MHz）；**iOS 26.6.2（`23G90`）纯内存成功启动至 SpringBoard 桌面与 App 资源库**（USB 3.0 仅用 17.1 秒传输 3.6 GiB `system26-prune.apfs`、FIPSPOST 23/23 全通过、`4,971+` 帧 120 Hz 刷新、触控与按键可用、退出后干净返回 `xnuloader`） |
| **Stage 4：Adreno 840v2（`0x44050a31`）硬件 Metal 与 Liquid Glass** | **实机验证通过** — Mesa 26.2.5（`libhakios-air.dylib`，含 A8xx CCU/缓存屏障与 `pixlodenable` 修复）+ `metal_driver.m`（`HakiosMetal.bundle`）+ `RELEASE` 版 UEFI（`byron-usb-hakios-release.img`，彻底消除 `DwcGetNextEvent` 黑条）：**Liquid Glass 毛玻璃效果基本正常**，Adreno 840v2 峰值达 `9,461` 次提交 / 5 秒（平均 `180 µs`/次），`21,370+` 帧 120 Hz 刷新，`backboardd`/`SpringBoard` 零崩溃 |
| **Stage 5：外设适配、流畅度、电量与音频（背光 / 震动 / ADSP / Wi-Fi 7 / 蓝牙 / 控制中心 / VM / 5G 蜂窝 / 120 Hz + GPU + 温控 / 电量计 / 麦克风 + 双扬声器）** | **实机验证通过（直连 LPASS DMIC 麦克风、双 NXP TFA9866 立体声扬声器、24 MHz Mach 时间基准、120 Hz 零拷贝显示、GPU/Metal 合批与调频、TI BQ27Z561 电量与充电、Wi-Fi 7、5G 蜂窝数据与 UI、背光、震动、ADSP、控制中心、VM 稳定性与蓝牙 A2DP 已通；语音通话与蓝牙远距断连暂缓）** — **Stage 5g 音频与 24 MHz 时间基准（`0010`）**：双 **NXP TFA9866** 立体声功放（`i2c13` `0x34`/`0x35`，`guard.c` 高通滤波与软件 PCM 限幅、热待机 `< 1 ms` 唤醒、ADSP 播放/录音 SMMU 区域隔离）、**直连 LPASS DMIC** 麦克风（`TX2_DEC2` + 2.4 MHz VA DMIC 时钟、清除复位态 `TX2/VA0 ADPT` 寄存器将底噪降至 -72 dBFS、`48,000 fps` `err=0` `0 reads short` `ring_overflows=0`）以及 **19.2 MHz → 24 MHz Mach 时间基准缩放**（`hakios_mach_timebase.h` + `locore.s` EL0 trap `-3/-4` 快速路径，解决 iOS 26 `CoreAudio` 硬编码 24 MHz 导致被钳位在 `42,273 fps` 的问题，使音频速率恢复精确 `~48,000 fps`、消除卡顿与录音溢出断点）；**Stage 5f 流畅度与电量（`0009`）**、**SM8850 MPSS + IPA v5.5 5G 蜂窝**、**WCN786x Wi-Fi 7**、**控制中心（`CPU_SUBTYPE_ARM64E`）**、**VM/kmem**、**WCN7861 蓝牙 A2DP**、MIPI DCS 背光、PMIH010x 线性马达与双镜像 ADSP 均已实机验证 |

## 硬件工作情况

基于 **小米 17 Max（`byron`，SM8850）** 纯内存运行 **iOS 26.6.2（`23G90`）** 的实机硬件状态总览：

| 子系统 | 硬件规格 | 当前状态 | 说明 |
| --- | --- | --- | --- |
| **CPU 与调频** | SM8850 Oryon（XNU 内 5× Oryon-M + 2× Oryon-L Prime；Core 0 归 `xnuloader`） | **正常工作** | 7/7 核心在线（`park_small=0`）；触控感知 `scmi_perf=3` 动态调频（触控期 1.56/1.50 GHz 保底、100 ms 空闲快降、SM8850 82/88/94 °C 阶梯温控）+ PSCI retention |
| **内存、VM 与 DDR 带宽** | 16 GB LPDDR5X（XNU 可用窗口 `7935 MB`） | **正常工作** | `ZONE_MAP_VA_SIZE=12 GB` + 8 GB `compressor_pool_size` 封顶（移除 `vm_compression_limit=65536`，彻底消除 Jetsam `code 0xc` 强杀风暴，0 次强杀，`kmem_data` 翻倍）；`ramfs_getxattr` `Z_WAITOK` 修复与 `/private/var` 预热种子 |
| **控制中心与系统服务** | iOS 26.6.2（`23G90`）arm64e 用户态 | **正常工作** | `cpuid.c`/`kern_machdep.c` 上报 `CPU_SUBTYPE_ARM64E`（控制中心全部模块恢复显示）；修复 `mkimage26.py` 192 处宿主机软链污染，`locationd`/`suggestd`/`backboardd` 零崩溃 |
| **屏幕显示** | 1200×2608 120 Hz DSC OLED（`0xFC800000`） | **正常工作** | DPU 零拷贝直显（`fb_direct=1`，`VIG0/VIG1` + `apps_smmu` bank 2，0 SMMU 故障，9 ms 有界 `shownUntil` 扫出保护、`0` 次 GPU 死等超时）+ `MiniIOMobileFramebuffer`（`fb_hz=120`，实测持续直显高达 `118 fps`）+ `INTF_1` 实测 ~120 Hz；`RELEASE` 版 UEFI 画面纯净 |
| **GPU 与 Metal 加速** | Adreno 840v2（`0x44050a31`，Gen8.2.1） | **正常工作** | 内核 L1–L15 + 批量 SMMU 刷页（映射降至 `~200 µs`）+ 延迟/触控/温控感知 DCVS（`160–902 MHz`，`gpu_perf_max=14`）+ `gGPUSpare` 后台预分配池 + `GPU_PUSH_AGAIN_MS=4` + Mesa 26.2.5（`libhakios-air.dylib` 合入 `cbuf_written`、`is_shared` 禁止 shadow、尾部空纹理/UBO 槽位清零、FB 切换刷新与 `u_blitter`/compute 状态失效）+ `HakiosMetal.bundle`（`'LA08'` 零拷贝导入 + 16 ms 小表面刷新）；流畅度进一步提升（`backboardd` CPU 降 4.7 倍，零崩溃） |
| **触控屏** | Synaptics S3910P（`synaptics,tcm-spi`，QUPv3 wrap4 SE0 / GPII 1） | **正常工作** | 1200×2608（18×39 阵面）9.6 MHz SPI + SMMU SMR 5/6，系统内正常滑动点击操作 |
| **物理按键** | PMK8850 PON Gen3 + TLMM GPIO 101 | **正常工作** | 电源键、音量下、音量上通过 SPMI Arbiter v8 与 GPIO 正常工作 |
| **实时时钟（RTC）** | PMK8850 RTC（`0x6100`） | **正常工作** | 启动自动读取并同步宿主机时间戳 |
| **USB（引导传输）** | Qualcomm DWC3（`0xa600000`） | **正常工作** | `xnuloader` 支持 USB 3.0 超高速 fastboot，传输 3.6 GiB `system26-prune.apfs` 仅需 **17.1 秒**（~215 MB/s） |
| **看门狗保护** | Qualcomm Haven Hypervisor 虚拟看门狗 | **正常工作** | 异常卡死或空闲超时可自动冷重启回原厂 Android |
| **硬件背光与息屏/亮屏** | 面板 MIPI DCS `0x51`（`7..8191`，2 字节大端，Command 模式） | **正常工作** | `backlight=2` 接管 DSI `0x9ac0000` v2.10；`libhakios-brightness.dylib`（iOS 26 `CFDictionary` 滑块）与 `libhakios-backlight.dylib`（`BLSHBacklightOSInterfaceProvider` 电源键息屏/亮屏）均已实机通过 |
| **Wi-Fi 7** | WCN786x "Peach"（`17cb:110e`，SM8850 PCIe0） | **正常工作** | `pcie_wifi=4`：SM8850 PCIe0 + AOP QMP `wlan_pdc`（15/15）+ `wifi_peach.c`（弱符号桥接本地构建的 `ath12k.o`）+ iOS 26 `Apple80211` + `KEV_IEEE80211_CLASS` `MCLBYTES` 修复；实机已验证扫描（43 BSS）、WPA2/WPA3 关联、DHCP、Safari 上网（零丢包、零 DMA 失败）及与蓝牙共存 |
| **蓝牙** | WCN7861 "Brahma"（QUP3 SE5 UART `0x1994000`） | **部分工作（A2DP 音乐已通，远距断连暂缓）** | `bt=2 bt_delay=4`：8 路供电 + `C1A_E0` + `brhbtfw20.mbn` + 合并出厂射频校准 `brhbtnv20.b36`（`brhbcscal20.bin` + 本机 `calibration.bin`，79 段）+ `/chosen` Tag 2 `BD_ADDR` 同步 + 运行时 IBS 唤醒/休眠与 `0x34` PERI 跳过 + `net_test name`（设备名 `"iPhone"`）+ `BTAudioHALPlugin.driver`；**扫描、AirPods Pro 配对与 A2DP 音乐播放均已跑通**；**已知问题**：AirPods Pro 在一定距离或遮挡下仍会出现断连（`reason=0x8` 超时，暂缓后续射频/共存排查） |
| **线性马达（震动）** | PMIH010x HV-Haptics（`HAP530_HV`，SPMI bus 1 `0x7f0/0x7f1/0x7f2`） | **正常工作** | `haptic=5`（`lra-period-us=5882`）：三通道校准与驱动就绪，`AHSFirmwareReadyNotifier` 与 `/dev/hakios-haptic` 实机已可用 |
| **ADSP（音频 DSP）** | SM8850 双镜像 PAS（`adsp_dtb` `0x24` + `adsp` `1`） | **正常工作** | `adsp=1`：TrustZone 双镜像验签通过并在 5.1 秒内上线，GLINK `IPCRTR`/`adsp_apps` 联通、11 个 QRTR 服务与 GPR/SPF 音频服务就绪，退出干净关闭 |
| **麦克风** | 直连 LPASS DMIC（`TX2_DEC2` + LPI DMIC0..5，TLMM 使能 164/165） | **正常工作** | `mic=4`：2.4 MHz VA DMIC 时钟、清零 `TX2/VA0 ADPT`（静音底噪 -72 dBFS）、+12 dB 增益、90 优先级 ADSP 采集（10 ms 周期、`48,000 fps`、`err=0`、`0 reads short`、`ring_overflows=0`）→ `/dev/hakios-mic`（语音备忘录录音流畅清晰） |
| **扬声器** | 双 NXP TFA9866（`i2c13@1980000`，`0x34`/`0x35`，`PRI_TDM_RX_0`） | **正常工作** | `sound=4`：双 TFA9866 立体声初始化（`MANSTATE=9`、`SD0/SD1 LIVE`、热待机 `< 1 ms` 唤醒）、`guard.c` 高通滤波与软件 PCM 限幅（-8.0 dB 上限）、4×10 ms ADSP 播放周期 + 24 MHz Mach 时间基准（CoreAudio 精确 `~48,000 fps`，提示音与回放流畅无卡顿） |
| **电池 / 电量计** | TI BQ27Z561（`i2c@a94000`，`0x55`，GPIO 52/53）+ PMIH010x CHGR（`0x726`） | **正常工作** | 纯只读开漏 GPIO I2C 读取 TI BQ27Z561（8000 mAh 设计容量、`byron` `strategy_fg` 9700/98% 映射曲线、每次采样后恢复引脚）+ SPMI bus 1 PMIH010x CHGR 观察口 + DWC3 USB 状态 + `AppleSMC`/`BatteryData`（`IOPMPowerSource`）；实机已验证电量百分比与充电状态正常 |
| **摄像头** | S5KHP9 / OV50M / IMX882 / OV32D40 | **暂未启用** | `cam=0 cam8850=0` |
| **蜂窝基带** | SM8850 MPSS + IPA v5.5 / GSI v5.0 | **正常工作（5G/LTE 上网与 UI 已通；通话/热点待完善）** | `modem=1`：纯内存 MPSS/RMTFS/TFTP/QMI + SM8850 Android IPA v5.5（BCM `x/y`、`0xb000` SRAM、QMI `0x21`、ep17/ep24）+ `en1` 5G/LTE 移动数据上网（`net_test cell`）+ NAS 中文运营商名 + 状态栏 5G 信号格（`sb_cellular.c`）+ 设置 → 蜂窝网络可进入（`libhakios-cellular.dylib` 拦截 `MobileGestalt_get_*` + `23G90` `keep_sim_fields`）；语音通话（VoLTE/IMS）与蜂窝/热点实时开关待后续阶段 |
| **传感器** | ADSP / SSC 传感器 | **暂未启用** | `sensors=0` |
| **UFS 存储** | 512 GB UFS 4.1（`ufshc@1d84000`） | **只读 / 纯内存模式** | UEFI `UFSDxe` 补丁已通；iOS 100% 驻留 RAM 运行，零写入物理分区 |

### Stage 1 实机点亮关键修复（SM8850 / `byron`）

- **SMMUv2 状态交接（`PlatformSecLib`）**：启用 `ArmSmmuDetach` 保留 `NAMEDNODE_Display` 全部 11 项显示流 SID，同时清理原厂 ABL 遗留的 UFS（`0x60`）/ USB0（`0x40`）SMR 表项，避免 `HALIOMMU` 重复写入触发 ARM SMMUv2 `MULTI-HIT` DMA 故障。
- **XPU 锁定 SPMI 防护（`SpmiGuardDxe`）**：拦截并保护高通 `SPMI` 协议调用，防止 `SPSSDxe` / `UsbConfigDxe` 访问受 XPU 保护的通道时触发同步异常。
- **原厂 DXE 确定性补丁工具（`tools/patch_byron_dxe.py`）**：带指令码校验、不修改原始 `.efi`，在本地生成 `.patched.efi`：
  - `UFSDxe`：在 `DME_PEER_GET(0x0002)` 前退出 UniPro HIBERN8，忽略过期软件 hibern8 标志，并通过 `START STOP UNIT`（Active）唤醒 W-LU `0xD0`。
  - `TzDxeLA`：设置 `LoadSecureAppsDone = 1`，避免二级引导重复加载安全应用触发断言。
  - `UsbConfigDxe`：跳过交接阶段的 `HAL_IOMMU` `"USB0"` detach 分支。
  - `ButtonsDxe`：将扫描码 `0x102` 映射为回车键（`0x0d`）。
- **SMBIOS / `DDRInfoDxe` ABI 不匹配（`byron.dsc`）**：SM8850 的 `DDRInfoDxe` 协议版本为 `0x80000`，虚表槽位相比 `0x70000` 头文件偏移，导致 `SmBiosTableLib` 栈溢出；改用 `SmBiosTableLibNull` 后 `SmBiosTableDxe` 正常运行。
- **Stage 1 只读安全保障**：`XnuLoader` 与 `loader.efi`（`-DLOADER_NO_LOGDUMP_WRITE`）仅将日志保留在内存中，零 UFS 写入，重启即可回到原厂 Android。

## 目录结构

```text
.
├── device/
│   ├── hakios/byron/          HakiOS 设备包：board.dts、soc.dtsi 及硬件说明
│   └── uefi/byron/            Mu-Silicium 平台包（byronPkg，纯源码）
├── docs/
│   ├── hardware-byron.md      脱敏硬件参数与内存布局记录
│   └── porting-plan.md        WSL 构建步骤与 Stage 1–5 路线图
├── patches/
│   └── hakios-pudding/        按阶段整理的 HakiOS 内核与用户态干净补丁（0001–0011，不含闭源固件与外部 GPL 目标文件）
├── scripts/
│   ├── check-privacy.py       提交前隐私检查脚本（阻止提交设备指纹与私有文件）
│   └── install-hooks.sh       安装本地 pre-commit 隐私检查钩子
├── tools/
│   ├── patch_byron_dxe.py     SM8850 原厂 DXE 确定性二进制补丁工具
│   ├── pack_byron_boot.py     Android boot v0 打包与端到端校验工具
│   ├── check_reserved_ranges.py  UEFI MemoryMapLib 与保留内存区间校验脚本
│   └── ...                    FDT / DTBO 解析与辅助工具
├── .gitignore                 忽略本地 dump、固件、镜像及上游源码目录
├── README.md
└── README_zh-CN.md
```

`upstream/`（克隆的上游 HakiOS / Mu-Silicium 源码）、`device-dump/`（从真机提取的所有文件）与 `notes/` 均为**本地目录**且已被 `.gitignore` 忽略，仅供本地编译使用，严禁推送到远程仓库。

## 隐私与安全约定

本仓库严格**不包含任何单机设备指纹与厂商闭源二进制文件**：

- 不包含序列号、IMEI/MEID、Wi-Fi 或蓝牙 MAC 地址；
- 不包含屏幕 Panel Cell ID / OLED 写保护数据；
- 不包含精确系统构建指纹或设备唯一标识字符串；
- 不包含实机 DTB/DTS、属性 dump、`boot`/`vendor_boot` 镜像、基带/蓝牙镜像或原厂 `.efi`/`.depex` 固件。

每次提交前请运行：

```sh
python3 scripts/check-privacy.py
```

建议克隆后安装 pre-commit 钩子以在每次提交时自动校验：

```sh
sh scripts/install-hooks.sh
```

## 构建与启动概览

1. 在 WSL2 + Ubuntu 24.04 中安装 `clang-19`/`20`、`lld`、`nasm`、`dtc` 以及 `theos` + `iPhoneOS16.5.sdk`。
2. 使用 `tools/patch_byron_dxe.py` 对本地提取的 `byron` 原厂 DXE 打补丁，并基于 `device/uefi/byron` 编译 `SILICIUM_UEFI.fd`（支持 `DEBUG` 与 `RELEASE`）。
3. 编译 HakiOS `loader.efi`（Stage 1 纯内存测试启用 `-DLOADER_NO_LOGDUMP_WRITE`），使用 `tools/pack_byron_boot.py` 打包 `BootShim + SILICIUM_UEFI.fd + byron-usb.payload + device-tree.dtb`。
4. 纯内存引导并验证 USB fastboot：
   ```powershell
   adb reboot bootloader
   fastboot boot device-dump\build\uefi\byron-usb-hakios.img
   fastboot -s xnuloader get_staged xnuloader-log.txt
   ```
5. Stage 2 & 3：使用 `TOOLCHAIN=llvm` 编译 HakiOS XNU `12377.121.6` 内核，解包官方 iOS 26.6.2（`23G90`）IPSW 并完成 `pacstrip`、`fips26.py`、`inj26.sh`、`root26-darwin.sh` 与 `mkimage26.py --prune`，使用 `RELEASE` 版 UEFI（`byron-usb-hakios-release.img`，避免 `DEBUG` 版 `UsbDeviceDxe` 在显存上打印 `DwcGetNextEvent`）纯内存启动 iOS 26.6.2。

完整命令请参见 [`docs/porting-plan.md`](docs/porting-plan.md)。

## 目标系统

- 目标 Darwin / iOS 用户态：**iOS 26.6.2（23G90）**，arm64e，与 SM8850 社区参考移植保持一致。
- 采用 HakiOS 的 Linux 可构建设备包规范（`board.dts` + `soc.dtsi`），无需 macOS 宿主机。

## 许可与免责声明

- HakiOS 板级设备包遵循上游 HakiOS / MIT 许可，衍生自 XNU 的部分保留 APSL 2.0 许可。
- Mu-Silicium 平台包遵循 BSD-2-Clause-Patent 许可。
- 本仓库不分发任何 Apple 文件、厂商闭源固件或设备专属二进制；请自行从本人设备与官方 IPSW 获取。

HakiOS 为独立研究项目，与 Apple、Qualcomm 或 Xiaomi 无任何关联。文中提及 “Apple”、“iOS”、“XNU”、“iPhone” 仅用于说明代码适配对象。
