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
| **Stage 4：Adreno Gen8（`0x44050a31`）Metal / Liquid Glass 与外设完善** | 下一步 — 适配 A8xx Metal 渲染后端（或 Turnip Vulkan `metal2vulkan` 桥接）以启用 Liquid Glass 毛玻璃材质（当前上游 `HakiosMetal.bundle` 仅含 A6xx `0x6030500` 表），并跟进 Wi-Fi / 蓝牙 / 音频 / 背光 |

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
