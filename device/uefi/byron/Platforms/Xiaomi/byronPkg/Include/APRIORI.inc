APRIORI DXE {
  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf
  INF QcomPkg/Drivers/IortDtDxe/IortDtDxe.inf

  INF Binaries/byron/EnvDxeEnhanced/EnvDxeEnhanced.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf
  INF byronPkg/Drivers/KernelInterruptBridgeDxe/KernelInterruptBridgeDxe.inf

  INF Binaries/byron/SmemDxe/SmemDxe.inf
  INF Binaries/byron/DALSys/DALSys.inf
  INF Binaries/byron/HWIODxeDriver/HWIODxeDriver.inf
  INF Binaries/byron/ChipInfo/ChipInfo.inf
  INF Binaries/byron/PlatformInfoDxeDriver/PlatformInfoDxeDriver.inf
  INF Binaries/byron/HALIOMMU/HALIOMMU.inf
  INF Binaries/byron/ULogDxe/ULogDxe.inf
  INF Binaries/byron/IPCCDxe/IPCCDxe.inf
  INF Binaries/byron/GlinkDxe/GlinkDxe.inf
  INF Binaries/byron/CmdDbDxe/CmdDbDxe.inf
  INF Binaries/byron/PwrUtilsDxe/PwrUtilsDxe.inf
  INF Binaries/byron/NpaDxe/NpaDxe.inf
  INF Binaries/byron/RpmhDxe/RpmhDxe.inf
  INF Binaries/byron/MailboxDxe/MailboxDxe.inf
  INF Binaries/byron/QcomScmiDxe/QcomScmiDxe.inf
  INF Binaries/byron/VcsDxe/VcsDxe.inf
  INF Binaries/byron/ClockDxe/ClockDxe.inf
  INF Binaries/byron/ICBDxe/ICBDxe.inf
  INF Binaries/byron/ShmBridgeDxeLA/ShmBridgeDxeLA.inf
  INF Binaries/byron/ScmDxeCompat/ScmDxeCompat.inf
  INF Binaries/byron/DALTLMM/DALTLMM.inf
  INF Binaries/byron/Qup/Qup.inf
  INF Binaries/byron/I2C/I2C.inf
  INF Binaries/byron/EXFG/EXFG.inf
  INF Binaries/byron/ExLoadSw/ExLoadSw.inf
  INF Binaries/byron/I3CMaster/I3CMaster.inf
  INF Binaries/byron/SPMI/SPMI.inf
  INF byronPkg/Drivers/SpmiGuardDxe/SpmiGuardDxe.inf
!if $(TARGET) == DEBUG
  INF byronPkg/Drivers/DiagDxe/DiagDxe.inf
!endif

  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf

  INF Binaries/byron/PmicDxe/PmicDxe.inf
  INF Binaries/byron/DiskIoDxe/DiskIoDxe.inf
  INF Binaries/byron/PartitionDxe/PartitionDxe.inf

  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf

  INF Binaries/byron/SdccDxe/SdccDxe.inf
  INF Binaries/byron/UFSDxe/UFSDxe.inf

  INF FatPkg/EnhancedFatDxe/Fat.inf

  INF Binaries/byron/TzDxeLA/TzDxeLA.inf

  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf

  INF Binaries/byron/DDRInfoDxe/DDRInfoDxe.inf
  INF Binaries/byron/FeatureEnablerDxe/FeatureEnablerDxe.inf
  INF Binaries/byron/PILProxyDxe/PILProxyDxe.inf
  INF Binaries/byron/PILDxe/PILDxe.inf
  INF Binaries/byron/SPSSDxe/SPSSDxe.inf

  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf
  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf
  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  INF Binaries/byron/SPI/SPI.inf
  INF Binaries/byron/PmicGlinkDxe/PmicGlinkDxe.inf
  INF Binaries/byron/UsbPwrCtrlDxe/UsbPwrCtrlDxe.inf
  INF Binaries/byron/QcomChargerDxeLA/QcomChargerDxeLA.inf
  INF Binaries/byron/ChargerExDxe/ChargerExDxe.inf
  INF Binaries/byron/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf
  INF Binaries/byron/XhciPciEmulation/XhciPciEmulation.inf
  INF Binaries/byron/XhciDxe/XhciDxe.inf

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  INF Binaries/byron/UsbMsdDxe/UsbMsdDxe.inf
  INF Binaries/byron/UsbDeviceDxe/UsbDeviceDxe.inf
  INF Binaries/byron/UsbConfigDxe/UsbConfigDxe.inf
  INF Binaries/byron/UsbInitDxe/UsbInitDxe.inf
  INF Binaries/byron/ButtonsDxe/ButtonsDxe.inf
  INF Binaries/byron/TsensDxe/TsensDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/byron/DisplayDxe/DisplayDxe.inf
!else
  INF SiliciumPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/byron/CPRDxe/CPRDxe.inf
!endif
  INF Binaries/byron/GpiDxe/GpiDxe.inf
  INF Binaries/byron/UCDxe/UCDxe.inf
  INF Binaries/byron/RngDxe/RngDxe.inf

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF MdeModulePkg/Universal/Console/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

  INF Binaries/byron/RscDxe/RscDxe.inf
}
