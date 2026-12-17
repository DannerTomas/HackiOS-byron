# 详细移植进度跟踪（`byron` — 小米 17 Max）

[English](progress.md) | **简体中文** | [← 返回 README](../README_zh-CN.md)

本文档记录 **小米 17 Max（`byron`，SM8850 "Canoe"）** 纯内存运行 **HakiOS / HackiOS**（`XNU 12377.121.6` + `iOS 26.6.2 / 23G90`）的分阶段技术细节、实机指标与补丁索引。

## 阶段记录

### Stage 0 — 硬件清点与设备包
- 完成 50/50 保留内存区间全覆盖核查（0 重叠），详见 [`docs/hardware-byron.md`](hardware-byron.md)。
- 构建 HakiOS 板级设备包（`device/hakios/byron/{board.dts,soc.dtsi}`），通过 `tools/boards.py check` 校验。
- 完成 Mu-Silicium UEFI（`device/uefi/byron`，`DEBUG` / `RELEASE` 双构建）、原厂 DXE 确定性补丁工具（`tools/patch_byron_dxe.py`）与 Android boot v0 打包工具（`tools/pack_byron_boot.py`）。

### Stage 1 — 纯内存 UEFI 与 `xnuloader` USB Fastboot
- **SMMUv2 交接（`PlatformSecLib`）**：启用 `ArmSmmuDetach` 保留 `NAMEDNODE_Display` 全部 11 项显示流 SID，同时清理原厂 ABL 遗留的 UFS（`0x60`）/ USB0（`0x40`）SMR 表项，避免 `HALIOMMU` 重复写入触发 `MULTI-HIT` 故障。
- **XPU 锁定 SPMI 防护（`SpmiGuardDxe`）**：保护高通 `SPMI` 协议调用，避免受 XPU 保护通道触发同步异常。
- **原厂 DXE 补丁（`tools/patch_byron_dxe.py`）**：
  - `UFSDxe`：在 `DME_PEER_GET(0x0002)` 前退出 UniPro HIBERN8，忽略过期软件 hibern8 标志，通过 `START STOP UNIT` 唤醒 W-LU `0xD0`。
  - `TzDxeLA`：二级引导置 `LoadSecureAppsDone = 1`。
  - `UsbConfigDxe`：跳过 `"USB0"` detach 分支。
  - `ButtonsDxe`：扫描码 `0x102` 映射回车键（`0x0d`）。
- **SMBIOS / `DDRInfoDxe` ABI 适配**：SM8850 `DDRInfoDxe` 协议版本 `0x80000` 虚表偏移，切为 `SmBiosTableLibNull`。
- **实机结果**：`XNULOADER v3 | UEFI recovery`、`1200×2608 @ 0xFC800000`、USB 3.0 `18D1:D00D`（~215 MB/s）、`get_staged` 拉日志正常、零 UFS 写入。

### Stage 2 — XNU `12377.121.6` 内核、多核与基础驱动
- **实机结果**：7/7 SMP 核心在线（`5× Oryon-M + 2× Oryon-L Prime`，Core 0 归 `xnuloader`）、`7935 MB` 内存窗口、APFS ramdisk 挂载、PID 1 `/sbin/launchd` 就绪。
- 通过驱动：`display-scan`（121.4 Hz）、`scmi-perf` 双集群调频、`ddr-rpmh`、`buttons-pmic`（PMK8850 PON Gen3 + GPIO 101，628/628 零失败）、`PMK8850 RTC`、`Synaptics S3910P` TouchComm SPI（1200×2608，9.6 MHz SPI + SMMU SMR 5/6）。

### Stage 3 & Stage 4 — Adreno 840v2 GPU、iOS 26.6.2（`23G90`）与硬件 Metal
- **Adreno 840v2（`0x44050a31`，Gen8.2.1）**：L1–L15 全通（GMU/HFI/SQE/ZAP PAS 13/DCVS 160–1200 MHz）。
- **iOS 26.6.2（`23G90`）**：USB 3.0 传输 3.6 GiB `system26-prune.apfs` 仅需 `17.1 s`；FIPSPOST 23/23 全过；进入 SpringBoard 桌面与 App 资源库。
- **硬件 Metal 与 Liquid Glass**：Mesa 26.2.5（`libhakios-air.dylib`，含 A8xx CCU/缓存屏障与 `pixlodenable`）+ `HakiosMetal.bundle` + `RELEASE` 版 UEFI（消除 `DwcGetNextEvent` 叠字）；峰值 `9,461` 次提交 / 5 秒，`backboardd`/`SpringBoard` 零崩溃。

### Stage 5 — 外设、性能、电量、音频与显示同步

| 子阶段 | 补丁 | 关键实现与实机指标 |
| --- | --- | --- |
| **5a：背光、线性马达、ADSP** | `0004` | MIPI DCS `0x51`（`7..8191`，2 字节大端）经 DSI `0x9ac0000` v2.10 + `libhakios-brightness.dylib` / `libhakios-backlight.dylib`（亮度滑块 + 息屏/亮屏）；PMIH010x HV-Haptics（`HAP530_HV`，`lra-period-us=5882`）；SM8850 双镜像 PAS ADSP（`adsp_dtb` `0x24` + `adsp` `1`，5.1 s 上线，11 个 QRTR 服务，GPR/SPF 就绪） |
| **5b：蓝牙（WCN7861）** | `0006` | `bt=2 bt_delay=4`：8 路供电 + `C1A_E0` + `brhbtfw20.mbn` + 合并射频校准 `brhbtnv20.b36`（79 段）+ `/chosen` Tag 2 `BD_ADDR` + 运行时 IBS + `0x34` PERI 跳过 + `BTAudioHALPlugin.driver`；扫描、AirPods Pro 配对与 A2DP 音乐已通（**已知问题**：远距/遮挡断连 `reason=0x8`，暂缓） |
| **5c：Wi-Fi 7（WCN786x）** | `0005` | `pcie_wifi=4`：SM8850 PCIe0 + AOP QMP `wlan_pdc`（15/15）+ `wifi_peach.c`（弱符号桥接本地 `ath12k.o`）+ iOS 26 `Apple80211` + `KEV_IEEE80211_CLASS` `MCLBYTES` 修复；扫描（43 BSS）、WPA2/WPA3、DHCP、Safari 上网（零丢包/零 DMA 故障）与蓝牙共存已通 |
| **5d：控制中心、VM 与预热种子** | `0007` | `cpuid.c`/`kern_machdep.c` 上报 `CPU_SUBTYPE_ARM64E`（完整控制中心）；`ZONE_MAP_VA_SIZE=12 GB` + 8 GB `compressor_pool_size` 封顶（0 次 Jetsam `code 0xc` 强杀）；修复 `mkimage26.py` 192 处宿主机软链；`ramfs_getxattr` `Z_WAITOK`；`/private/var` 预热种子 |
| **5e：5G/LTE 蜂窝** | `0008` | `modem=1`：纯内存 MPSS/RMTFS/TFTP/QMI + SM8850 Android IPA v5.5（BCM `x/y`、`0xb000` SRAM、QMI `0x21`、ep17/ep24）+ `en1` 5G/LTE 上网 + NAS 中文运营商名 + 状态栏 5G 信号格（`sb_cellular.c`）+ 设置 → 蜂窝网络（`libhakios-cellular.dylib` + `keep_sim_fields`）；VoLTE/IMS 语音通话与实时开关待续 |
| **5f：120 Hz 零拷贝直显、GPU/温控与电量** | `0009` | DPU 零拷贝直显（`fb_direct=1`，`VIG0/VIG1` + `apps_smmu` bank 2，0 SMMU 故障）；GPU 批量 SMMU 刷页（`~200 µs`）；触控感知 CPU `scmi_perf=3` 与 GPU DCVS（`160–902 MHz`，82/88/94 °C 阶梯温控）；`gGPUSpare` 后台预分配池；纯只读 TI BQ27Z561 电量计（`i2c@a94000`，`0x55`，8000 mAh，`strategy_fg` 9700/98%）+ PMIH010x CHGR（`0x726`）→ `IOPMPowerSource` |
| **5g：DMIC 麦克风、双 TFA9866 扬声器与 24 MHz 时间基准** | `0010` | 直连 LPASS DMIC（`TX2_DEC2`，2.4 MHz VA 时钟，清零 `TX2/VA0 ADPT` 使静音底噪降至 -72 dBFS，+12 dB 增益，`48,000 fps`，`err=0`，`0 reads short`，`ring_overflows=0`）；双 NXP TFA9866 立体声功放（`i2c13` `0x34`/`0x35`，`MANSTATE=9`，热待机 `< 1 ms`，`guard.c` 高通 + `-8.0 dB` 软件限幅）；**19.2 MHz → 24 MHz Mach 时间基准缩放**（`hakios_mach_timebase.h` + `locore.s` EL0 `-3/-4` 快速路径）修复 iOS 26 `CoreAudio` 被钳位在 `42,273 fps` 的根因，恢复精确 `~48,000 fps`（欠载 `60 → 1`） |
| **5h：Mesa/AIR 同步、`'LA08'` 零拷贝与有界扫出保护** | `0011` | 合入 Mesa 26.2.5 `0010`（`cbuf_written`）、`0011`（`is_shared` 禁止 shadow）、`0019`（`fd_context_all_dirty` + 尾部空纹理槽位清零）、`0021`（`zero_ubo_mem`）；`air_metal.c` FB 切换 `pipe->flush()` 与 `u_blitter`/compute 状态失效；`drawable.m` 零拷贝支持 `'LA08'`；`metal_driver.m` 小表面全哈希与 16 ms 轮询；9 ms 有界 `shownUntil` 扫出保护（`0` 次 GPU 死等超时，实测持续直显达 `118 fps`） |

### Stage 6 — SM8850 Titan 1080 摄像头适配（`0012`、`0013`、`0014`、`0015`）
- **Phase 1（实机通过）**：
  - 打通 `byron` 摄像头供电（RPMh VRM `BOB2` + `PM8010@c` LDO + SPMI-1 只读回读）、`cambistmclkcc` 19.2 MHz XO MCLK 及 QUPv3 软件 I2C，实机读出两颗 D-PHY4 传感器 Chip ID：前置 `OV32D40`（`slot 1`，`0x5632 @ 0x300a`）与后置超广角 `OV50M40`（`slot 2`，`0x504d @ 0x300b`）。
  - 打通 Titan 1080 `TPG15 -> CSID0 -> VFE0 (WM 0x17 @ 0x2c00) -> apps_smmu (SID 0x1c00, ctx 79) -> DDR` RAW10 真实 DMA 采集（`frames=3`，0 SMMU 故障）。
- **Phase 2 — 真实 MIPI CSI-2 采图突破（实机通过）**：
  - 扩展 `components/camera/tools/camsensor.py` 解析 `byron` 原厂 V6.1.4 sensormodule `.bin`，在本地生成 `RWCTAB02` 寄存器表（`camera-ov32d40.tab`、`camera-ov50m40.tab`，GBRG 拜耳阵列，黑电平 64）。
  - 结合 `camera.ko` 与 `camcc-canoe.ko` 逆向及实机扫描定位 4 个 SM8850 Titan 1080 硬件关键点：
    1. `CSI2_RX_CFG0` 的 `phy_sel` 为 **1-based（`csiphy_idx + 1`）** 而非 0-based（`CSIPHY2 -> 3`、`CSIPHY4 -> 5`）。
    2. `CSIPHY v2.4.0` D-PHY4 时钟通道必须写 `0x0e28 = 0x04`（`CSIPHY_V240_CLK_EN_SEL`），状态由 `0xd3` 变为 `0xd4`。
    3. `CSID_BUF_DONE_CLEAR` 与 `CSID_RDI0_IRQ_CLEAR` 均需触发 `CSID_IRQ_CMD (0x110) = 1`；每帧 `SOF` 切换写入槽位必须同时下发 **`CSID_AUP_CMD (0x118)` + `CSID_RUP_CMD (0x114)` + `CSID_RUP_AUP_CMD (0x11c) = 1`**。
    4. 遵循 `camcc-canoe.ko` 关键时钟策略，在传感器切换间保持 `camcc` GDSC/PLL 温热（消除第二次启动时 `TFE0`/`CAMNOC` 总线挂死）；`camcc_pll0` 与 `camcc_pll3` 按 Lucid Evo `RESET_N=1 -> OPMODE=1` 时序并保留硬件 `PROCESS_CAL_L_VAL`，均在 `< 1 ms` 内锁定（`mode=0xe0000005`）。
- **Phase 3 — `/dev/hakios-camera` Darwin 驱动与无头端到端自检（`cam8850=6/7`，实机全通）**：
  - 实现兼容 iOS `libhakios-capture.dylib`（`cameracaptured`）与 `libhakios-camapp.dylib`（`Camera.app`）的 `/dev/hakios-camera` 字符设备（`cam8850=6`，120 B 帧头 + 24 B 命令 ABI、3 槽 `kmem_alloc` 环形缓冲、OmniVision `REGS_OV16` group-hold 原子曝光/增益/VTS 更新、前后摄热切换、1.5 s 空闲自动断电）。
  - 静音黑屏端到端内核自检（`cam8850=7`，`bl_level=0 adsp=0 haptic=0`）实机达成 **`rear1=PASS front=PASS rear2=PASS => ALL_PASS`**：
    - 后置 `OV50M40` mode 1（`4096×3072` RAW10 @ 30 fps，`CSIPHY2`）：`bd=6/6`、`sof=6`、`279 ms`、`rx_err=0`、`0` SMMU 故障，3 槽全写满真实像素（`sent=0`，`3,932,160` words/槽），AE 更新与 2 帧生效校验 `ae=1/1`。
    - 前置 `OV32D40` mode 1（`3264×2448` RAW10 @ 30 fps，`CSIPHY4`）：`bd=6/6`、`sof=6`、`283 ms`、`rx_err=0`、`0` SMMU 故障，3 槽全写满真实像素（`sent=0`，`2,496,960` words/槽），AE 校验 `ae=1/1`。
    - 后置 `OV50M40` 二次切回（`rear2`）：`bd=4/4`、`sof=4`、`212 ms`、`rx_err=0`，3 槽全满（`sent=0`）。
  - **Phase 4 — iOS 26.6.2 `Camera.app` 实机预览、原厂 V6.1.4 色彩与画面比例闭环（`0013`，实机通过）**：
    - **用户态稳定性（`inject_capture.c` + 系统镜像）**：在本地 `system26-prune.apfs` 补齐 17 个核心 Camera / CoreImage / PortraitFilters `.metallib`；解耦 `flashlight_done`/`camera_done`；Hook 两个 `BWFigCaptureDeviceVendor` 工厂；将 `23G90` 降噪/融合方案 `4 → 2 (GNR)` 并对齐 `CMCapture` 压缩能力（`cameracaptured` 零崩溃）。
    - **默认后摄与开机功耗（`camera_device.c` + `run.c`）**：UEFI 设备树 `/arm-io/isp` 新增 `camera-front = 1`；取消在 `device_request_streams()` 中提前启动采集线程（改为在 `stream_start()` 启动、`device_relinquish_streams()` 停止），修复首次打开默认前摄及开机前摄空跑问题。
    - **原厂 V6.1.4 色彩标定与拜耳相位修复（`camtuning.py`、`camsensor.py`、`camera_sm8850.c`）**：扩展 `camtuning.py` 支持高通 Chromatix **Parameter Parser V6.1.4**（`cc14_ipe_v2` CCM + `lsc502_tfe_v2` 17×13 LSC），本地生成 `camera-ov50m40.isp`（27 组 CCM / 8 组 LSC）与 `camera-ov32d40.isp`（22 组 CCM / 8 组 LSC）；修正 `camsensor.py` `parse_v6()` CFA 偏移 `mw[7] → mw[1]`（两颗传感器所有模式均为 `BGGR = 3`），彻底消除严重偏色。
    - **画面比例与 `AppleM2ScalerCSCDriver`（`MiniM2Scaler.cpp` + `inject_capture.c`）**：移植 `AppleM2ScalerCSCDriver` 到 XNU IOKit；Hook `-[BWPixelTransferNode renderSampleBuffer:forInput:]` 从 `output.liveFormat/videoFormat/resolvedVideoFormat` 获取真实输出尺寸（`1200×2608`）并注入保比例 `FinalCropRect`（`0.000, 0.193, 1.000×0.614`），彻底解决 `1.63×` 纵向拉伸。
    - **预览卡顿缓解（`camera_sm8850.c`）**：调整 `darwin_start()` 为先启动 `csiphy_dphy4_up()` 再复位/布防 `CSID0/VFE0`；遇到 `0x91e04` 停帧时执行 2 ms 级 `CSID0+VFE0` 软重布防（替代 3.5–4.5 s 全链路重启）；补写 `0x3840`（`VTS[23:16]`）并避开 `SOF` 写 I2C 曝光；保持软重启期间帧计数单调递增。
    - **实机验证**：首次打开默认后摄（`OV50M40`），前后摄切换正常，色彩自然、画面无拉伸、卡顿显著减少，`4032×2268` 静图拍照耗时 `80–108 ms`。
  - **Phase 5 — 四摄全通（EPD C-PHY3 主摄 `S5KHP9` + 长焦 `IMX882`）、去噪清晰度、后置双摄与 `xnuloader` 1 小时超时（`0014`，实机通过）**：
    - **`xnuloader` 调试超时修复（`othercore.c`、`run.c`）**：将 `HOST_SILENCE_SECONDS` 由 `30 s` 提升至 `3600 s`，并在内核返回 loader 时刷新 `host_last_cmd`，彻底避免拉取日志前自动重启回安卓（已连续 7+ 次冷启动实机验证）。
    - **画质清晰度与彩色网格噪点消除（`camera_isp.c`、`MiniM2Scaler.cpp`）**：将 `MiniM2Scaler.cpp` 的 `rot90` 缩放由最近邻改为双线性插值；在 `camera_isp.c` 中升级行缓存双线性去马赛克、水平邻域坏点抑制（DPC）、增益自适应 LSC 上限及保边 3×3 双边 NV12 色度降噪（主机 `camera_isp_test` 4/4 通过）。
    - **~7× I2C 初始化提速与 `camsensor.py` C-PHY 修复（`camera_sm8850.c`、`camsensor.py`）**：实现 400 kHz I2C、连续寄存器突发写与 16-bit 写支持（`OV50M40` `2850 → 403 ms`、`OV32D40` `520 → 80 ms`、`IMX882` `80 ms`、`S5KHP9` `1210 ms`）；修复 `camsensor.py` 的 `cphy = mw[34]` 与 `v > 65535` 电压换算。
    - **C-PHY 3-trio 双摄突破（后置主摄 `S5KHP9` + 长焦 `IMX882`，实机通过）**：结合 `camera.ko`（`cam_ife_csid_ver2_start`、`data_rate_settings_2_4_0_sh3s`）与 `camcc-canoe.ko` 静态逆向定位全部硬件条件：
      1. 开启 `CSIPHY1`/`CSIPHY3` 电源 `L3I_E0 @ 920 mV`，并将时钟配置为 `CSID 600 MHz`、`TFE0 (PLL3) 630 MHz`、`cphy_rx_clk_src 480 MHz`。
      2. 配置 `sh3s` 均衡与前导码（2.956 Gsps `S5KHP9` 使用 `eq14: 0x6c=0x1d, 0x8c=0x30` + `bist_3ph_arr_2_4_0`；2.0 Gsps `IMX882` 使用 `eq25: 0x6c=0x07, 0x8c=0x38`）。
      3. 在 `CSI2_RX_CFG1` 中启用 bit 2（`0x04` 完整 VC 位宽以区分 PDAF `VC=4`）及 **bit 8（`0x100` EPD 模式）**（`S5KHP9` 设为 `0x145`），彻底消除 `DL0/1/2_EOT_LOST` 与 `UNBOUNDED_FRAME`。
      4. 实现三星 `S5KHP9` 16-bit group-hold 曝光/增益/VTS 写入（`cam8850_s5k16_exposure_write`，`gain_unity=32`、`gain_max=2048`）。
    - **4 传感器 + 实时 AE 内核自检（`cam8850=7 step=3`）**：实机达成 **`wide=PASS ultra=PASS front=PASS tele=PASS => ALL_PASS`**（4 颗均 `rx_err=0/0`、`fsr=0x400`、`all3=1`；`S5KHP9` `4080×3072` `stride=5104` `bd=6/6` `ae=1/1`，`OV50M40` `bd=6/6` `ae=1/1`，`OV32D40` `bd=6/6` `ae=1/1`，`IMX882` `4096×3072` `bd=6/6`）。
    - **后置双摄（`0.5x`/`1x`）与前摄用户态接入（`camera.h`、`camera_sm8850.c`、`camera_device.c`）**：在 120 B 帧头 ABI 中兼容新增 `darwin_superwide`（`slot 2` `OV50M40`），将 `S5KHP9`（`slot 0`）设为默认 `PortTypeBack`（`1x`），新增 `PortTypeBackSuperWide`（`0x0372`，严格对齐 `N104` `Photo @ 30 fps` 与定焦 `ModuleActuatorID=0`），并将默认 `2.0x` 变焦重映射回 `1.0x`。
  - **Phase 6 — iOS 26 `Camera.app` 全流程完善：`S5KHP9` QoS + `AK7316` 对焦、拍照保存、`0.5x`/`1x` 双按钮盘与前摄方向修复（`0015`，实机通过）**：
    - **`S5KHP9` 流畅度、色彩与 `AK7316` 音圈马达自动对焦（`camera_sm8850.h`、`camera_sm8850.c`、`camera_isp.h`）**：配置 `CAMNOC_RT RT0` 实时总线 QoS（`lut=0x66655554/0x66666666`）、提升 `camcc_pll3` 至 `716 MHz`、长 I2C 突发让出调度；修正 `S5KHP9` 拜耳顺序为 `GBRG`（`2u`）并将 `TUNE_LIGHTS`/`TUNE_CCTS` 扩至 `12`（彻底消除红蓝反转）；驱动主摄 `AK7316` 霍尔 VCM（`i2c7` `0x0c`，`id=0x1c`，`HAKIOS_CAMERA_FOCUS`），实机验证点按对焦与连续对焦。
    - **拍照保存与首张防丢帧（`inject_capture.c`、`camera_device.c`）**：关闭无硬件支持的 ZSL/Deferred/Iris/DeepFusion/DigitalFlash/SIS 及 `FigCaptureSourceConfiguration` / `BWMultiStreamCameraSourceNodeConfiguration` 的硬件 GDC；新增 `BWUBNode` 静图透传并吞掉 `-16808` 协调器报错；在 `VideoOutputConfigurations` 收到增量更新（仅含 `CropRect`/GDC）时保留既有 `BufferPool`，修复首张拍照 `StillImage: no pool` 丢帧（后摄 `4224×2376` 与前摄 `4032×2268` 均可直接保存至相册）。
    - **`0.5x`/`1x` 展开式双按钮盘与单调变焦轮盘（`inject_camera_app.c`、`camera_device.c`）**：Hook `-[CAMZoomControl configureForContinuousZoomWithZoomFactor:zoomPoints:...]` 与 `configureForSingleCameraPlusToggle...`，将单路 `BackWide` 的 2 点配置 `[1.0, maxF]` 升级为 N104 双摄 3 点配置 `[1.0, 2.0, maxF] -> [0.5x, 1x, maxD*0.5]`（进入 mode=0 展开式 `0.5` / `1x` 双按钮盘），彻底消除 `0.5x -> 1x` 切 `BackSuperWide` 卡死/回弹循环，双向点按与轮盘变焦均单调顺滑。
    - **前摄正向预览（自拍镜像）与正向拍照保存（`camera_sm8850.c`、`inject_capture.c`、`MiniM2Scaler.cpp`）**：针对 `byron` 设备树前置 `OV32D40` `roll=270°`（与后摄 `90°` 差 180°），默认开启 `cam8850_flip_mask = (1u << 1)`（在 `camera_isp.c` 内做拜耳安全 180° 旋转）；在 `inject_capture.c` 同步转发 `BWPreviewStitcherNode` 的 `setFlipHorizontal:` / `setFlipVertical:` 到 `Preview Scaler`；反汇编 `VideoToolbox` 定位并修复 `MiniM2Scaler.cpp` 中 `kM2FlagFlipV`（bit 0）与 `kM2FlagFlipH`（bit 1）位定义写反的问题。
    - **实机验证**：iOS 26 `Camera.app` 完整链路实机通过——默认后置 `1x` 主摄 `S5KHP9`（色彩自然 + 自动对焦）、`1x ↔ 0.5x`（`OV50M40`）双向点按切换与变焦轮盘、前摄 `OV32D40` 正向自拍镜像预览、前后摄拍照保存正向入库均正常。

## 补丁索引（`patches/hakios/`）

| 补丁文件 | 说明 |
| --- | --- |
| `0001-scmi-perf-mpidr-topology.patch` | SM8850 Oryon MPIDR 拓扑与 SCMI 调频域 |
| `0002-ios26-linux-build-and-bluetool.patch` | Linux 交叉编译适配与 BlueTool shim |
| `0003-ios26-23g90-hooks-ycbcr500-mkjobs.patch` | iOS 26.6.2（`23G90`）hooks、YCbCr `500` 与 `mkjobs.py` |
| `0004-stage5-backlight-bt-ios26.patch` | 背光、震动、ADSP 与早期蓝牙适配 |
| `0005-stage5c-wifi7-wcn786x-peach-ios26.patch` | WCN786x Wi-Fi 7（`wifi_peach.c` + `Apple80211`） |
| `0006-stage5b-bt-wcn7861-shim-bdaddr-audiohal.patch` | WCN7861 蓝牙固件/校准、`BD_ADDR` 与 `BTAudioHALPlugin` |
| `0007-stage5d-arm64e-cc-vm-kmem-var-seed.patch` | `CPU_SUBTYPE_ARM64E`、VM/kmem 稳定性与 `/private/var` 预热 |
| `0008-stage5e-cellular-sm8850-ipa55-ios26-ui.patch` | SM8850 MPSS、IPA v5.5、5G 数据、状态栏与设置 UI |
| `0009-stage5f-gpu-120hz-thermal-battery.patch` | 120 Hz 零拷贝直显、GPU/CPU 温控调频与 BQ27Z561 电量计 |
| `0010-stage5g-dmic-mic-tfa9866-speakers-24mhz-timebase.patch` | 直连 LPASS DMIC、双 TFA9866 立体声扬声器与 24 MHz 时间基准 |
| `0011-stage5h-display-mesa-metal-sync.patch` | Mesa `0010/0011/0019/0021`、AIR 同步、`'LA08'` 零拷贝与 `shownUntil` 保护 |
| `0012-stage6-camera-sm8850.patch` | SM8850 Titan 1080 摄像头（`OV50M40` + `OV32D40` 实拍 RAW10、`/dev/hakios-camera`、`camsensor.py`） |
| `0013-stage6b-camera-color-aspect-m2scaler.patch` | iOS 26.6.2 `Camera.app` Hook、V6.1.4 CCM/LSC 与 `BGGR` 修复、`AppleM2ScalerCSCDriver`、比例 `FinalCropRect` 与防卡顿重布防 |
| `0014-stage6c-cphy3-all4-cameras-isp-denoise-xnuloader-timeout.patch` | 4 颗 SM8850 摄像头全通（EPD C-PHY3 `S5KHP9` + `IMX882`）、7× I2C 提速、后置 `0.5x`/`1x`+前摄、双线性/DPC/色度降噪 ISP 与 `xnuloader` 1 小时超时 |
| `0015-stage6d-s5khp9-af-qos-still-photo-dual-zoom-front-orientation.patch` | `S5KHP9` QoS/`GBRG` 与 `AK7316` VCM 自动对焦、`BWUBNode` 拍照保存与 `BufferPool` 保留、`0.5x`/`1x` 双按钮盘、前摄 `OV32D40` 正向预览/拍照与 `MiniM2Scaler` 翻转位修复 |
