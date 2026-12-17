# 小米 17 Max（`byron`）HakiOS / HackiOS 移植仓库

[English](README.md) | **简体中文**

将 **HakiOS / HackiOS**（Apple XNU `12377.121.6` 内核 + iOS `26.6.2` / `23G90` 用户态）移植至 **小米 17 Max**（代号 `byron`，型号 `2605EPN8EC`，高通 SM8850 "Canoe"、Adreno 840v2、1200×2608 120 Hz DSC 屏幕）。

全程采用 **100% 纯内存 `fastboot boot` + `xnuloader`** 运行，**绝不写入手机物理分区**。各阶段详细技术记录、实测指标与 `0001–0015` 补丁索引请见 **[`docs/progress_zh-CN.md`](docs/progress_zh-CN.md)**。

## 阶段路线图

- [x] **Stage 0** — 硬件清点、50/50 保留内存核查、板级 DTS 与 UEFI（`byronPkg`）
- [x] **Stage 1** — 纯内存 UEFI（`RELEASE` / `DEBUG`）+ `xnuloader` USB 3.0 fastboot（~215 MB/s）
- [x] **Stage 2** — XNU `12377.121.6` 内核、7/7 SMP 核心、Synaptics 触控、按键与 RTC
- [x] **Stage 3 & 4** — Adreno 840v2 GPU、iOS `26.6.2`（`23G90`）桌面与硬件 Metal / Liquid Glass
- [x] **Stage 5a–5h** — 背光、震动、ADSP、Wi-Fi 7、蓝牙 A2DP、控制中心、VM、5G 数据、120 Hz 直显、电量、麦克风与双扬声器
- [ ] **Stage 6** — SM8850 Titan 1080 摄像头（4 颗全传感器硬件采图全通；iOS 26 `Camera.app` 已实机验证后置主摄 `1x` `S5KHP9` + `AK7316` 对焦、超广角 `0.5x` `OV50M40`、前摄 `OV32D40` 正向预览/拍照、`0.5x`/`1x` 双按钮盘切换与拍照保存；长焦 `IMX882` UI 接入待续）与 ADSP/SSC 传感器

## 硬件工作情况

图例：🟢 正常工作 · 🟡 部分可用 / 完善中 · 🔴 暂未启用

| 子系统 | 硬件规格 | 状态 | 简述 |
| --- | --- | --- | --- |
| **CPU 与调频** | SM8850 Oryon（XNU 内 `5M + 2L`） | 🟢 正常 | 7/7 核心在线，触控感知 `scmi_perf=3` 与阶梯温控 |
| **内存与 VM** | 16 GB LPDDR5X（XNU `7935 MB`） | 🟢 正常 | 12 GB zone map，0 次 Jetsam 强杀，`/private/var` 预热 |
| **屏幕显示** | 1200×2608 120 Hz DSC OLED | 🟢 正常 | DPU 零拷贝直显（`fb_direct=1`，实测高达 `118 fps`） |
| **GPU 与 Metal** | Adreno 840v2（`0x44050a31`） | 🟢 正常 | Mesa 26.2.5 + `HakiosMetal` + `'LA08'` 零拷贝，流畅 Liquid Glass |
| **触控屏** | Synaptics S3910P（SPI） | 🟢 正常 | 1200×2608 多点触控正常 |
| **背光与息屏** | MIPI DCS `0x51`（DSI v2.10） | 🟢 正常 | 亮度滑块调节 + 电源键息屏/亮屏 |
| **按键与 RTC** | PMK8850 PON Gen3 + GPIO 101 | 🟢 正常 | 电源键、音量上下键与时间同步 |
| **USB（引导）** | Qualcomm DWC3 USB 3.0 | 🟢 正常 | `17.1 s` 传输 3.6 GiB 系统镜像 |
| **线性马达** | PMIH010x HV-Haptics（`HAP530_HV`） | 🟢 正常 | 三通道校准驱动 + `/dev/hakios-haptic` |
| **ADSP** | SM8850 双镜像 PAS | 🟢 正常 | TrustZone 验签、GLINK/QRTR/SPF 音频服务就绪 |
| **麦克风** | 直连 LPASS DMIC（`TX2_DEC2`） | 🟢 正常 | `48 kHz`、-72 dBFS 低底噪，语音备忘录录音正常 |
| **扬声器** | 双 NXP TFA9866（`0x34`/`0x35`） | 🟢 正常 | 立体声输出 + 24 MHz 时间基准（`~48,000 fps`，播放清晰） |
| **电池与充电** | TI BQ27Z561 + PMIH010x CHGR | 🟢 正常 | 只读 I2C 电量计（8000 mAh）+ 实时充电状态显示 |
| **Wi-Fi 7** | WCN786x "Peach"（PCIe0） | 🟢 正常 | WPA2/WPA3、DHCP、Safari 上网与蓝牙共存 |
| **5G/LTE 蜂窝** | SM8850 MPSS + IPA v5.5 | 🟡 部分 | 5G/LTE 上网、状态栏与设置 UI 已通；VoLTE 通话与热点待续 |
| **蓝牙** | WCN7861 "Brahma"（UART） | 🟡 部分 | 扫描、AirPods Pro 配对与 A2DP 播放已通；远距断连（`0x8`）暂缓 |
| **UFS 存储** | 512 GB UFS 4.1 | 🟡 只读 | UEFI 已打通；iOS 全程驻留 RAM（零分区写入） |
| **摄像头** | SM8850 Titan 1080（`S5KHP9` / `IMX882` C-PHY3；`OV50M40` / `OV32D40` D-PHY4） | 🟢 正常 | 4 颗传感器均硬件采图通过；iOS `Camera.app` 后置 `1x` 主摄（`S5KHP9` + `AK7316` 自动对焦）、`0.5x` 超广角（`OV50M40`）、前摄（`OV32D40`）预览、双向 `0.5x`/`1x` 按钮盘与轮盘变焦、前后摄拍照保存均已实机通过（`IMX882` 长焦 UI 待接入） |
| **传感器** | ADSP / SSC 传感器 | 🔴 未启用 | `sensors=0` |

> 详细技术进度与补丁清单：**[`docs/progress_zh-CN.md`](docs/progress_zh-CN.md)** · 硬件参数：**[`docs/hardware-byron.md`](docs/hardware-byron.md)**

## 目录结构

```text
.
├── device/
│   ├── hakios/byron/          HakiOS 设备包：board.dts、soc.dtsi
│   └── uefi/byron/            Mu-Silicium 平台包（byronPkg，纯源码）
├── docs/
│   ├── progress_zh-CN.md      详细阶段进度与补丁索引（中/英）
│   ├── hardware-byron.md      脱敏硬件参数与内存布局
│   └── porting-plan.md        WSL 构建指南与路线图
├── patches/
│   └── hakios/                按阶段整理的干净补丁（0001–0015，不含闭源固件）
├── scripts/
│   ├── check-privacy.py       提交前隐私检查脚本
│   └── install-hooks.sh       安装本地 pre-commit 钩子
├── tools/                     DXE 补丁工具、boot 打包与保留内存校验工具
├── README.md
└── README_zh-CN.md
```

`upstream/`、`device-dump/` 与 `notes/` 为**本地专用目录**（已 `.gitignore`），严禁推送。

## 隐私与安全约定

本仓库严格不包含任何单机设备指纹（序列号、IMEI/MEID、MAC、屏幕 ID、构建指纹）及厂商闭源二进制（实机 DTB、固件、`.efi`、IPSW）。每次提交前运行：

```sh
python3 scripts/check-privacy.py
```

## 快速构建与启动

1. 在 WSL2 Ubuntu 24.04 中准备 `clang-20`、`lld`、`nasm`、`dtc` 与 `theos`（`iPhoneOS16.5.sdk`）。
2. 运行 `tools/patch_byron_dxe.py` 处理本地 DXE，基于 `device/uefi/byron` 编译 `RELEASE` 版 UEFI 并用 `tools/pack_byron_boot.py` 打包 `byron-usb-hakios-release.img`。
3. 将 `patches/hakios/0001..0015` 应用到上游 HakiOS 代码树，使用 `TOOLCHAIN=llvm` 编译 XNU `12377.121.6`，经 `xnuloader` 纯内存启动（`fastboot boot` → `oem ramdisk` → `stage` → `oem run`）。

完整命令详见 [`docs/porting-plan.md`](docs/porting-plan.md)。

## 许可与免责声明

- HakiOS 设备包遵循上游 HakiOS / MIT 许可，衍生自 XNU 的部分保留 APSL 2.0 许可；Mu-Silicium 平台包遵循 BSD-2-Clause-Patent 许可。
- 本仓库不分发任何 Apple 文件、厂商闭源固件或设备专属二进制；HakiOS 为独立研究项目，与 Apple、Qualcomm 或 Xiaomi 无任何关联。
