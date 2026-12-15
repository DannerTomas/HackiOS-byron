##
#  Copyright (c) 2011 - 2022, ARM Limited. All rights reserved.
#  Copyright (c) 2014, Linaro Limited. All rights reserved.
#  Copyright (c) 2015 - 2020, Intel Corporation. All rights reserved.
#  Copyright (c) 2018, Bingxing Wang. All rights reserved.
#  Copyright (c) Microsoft Corporation.
#
#  SPDX-License-Identifier: BSD-2-Clause-Patent
##

################################################################################
#
# Defines Section - statements that will be processed to create a Makefile.
#
################################################################################
[Defines]
  PLATFORM_NAME                  = byron
  PLATFORM_GUID                  = F365ECFF-923B-55B4-AF04-4995B26D5311
  PLATFORM_VERSION               = 0.1
  DSC_SPECIFICATION              = 0x00010005
  OUTPUT_DIRECTORY               = Build/byronPkg
  SUPPORTED_ARCHITECTURES        = AARCH64
  BUILD_TARGETS                  = RELEASE|DEBUG
  SKUID_IDENTIFIER               = DEFAULT
  FLASH_DEFINITION               = byronPkg/byron.fdf
  USE_CUSTOM_DISPLAY_DRIVER      = 0

  #
  # 0 = SM8850-AC
  # 1 = SM8850-5-AC
  # 2 = SM8850-1-AD
  #
  SOC_TYPE                       = 0

!include KaanapaliPkg/KaanapaliPkg.dsc.inc

[PcdsFixedAtBuild]
  #
  # DDR Memory
  #
  gArmTokenSpaceGuid.PcdSystemMemoryBase|0x80000000

  #
  # UEFI Stack
  #
  gArmPlatformTokenSpaceGuid.PcdCPUCoresStackBase|0xA760D000
  gArmPlatformTokenSpaceGuid.PcdCPUCorePrimaryStackSize|0x40000

  #
  # SMBIOS
  #
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemManufacturer|"Xiaomi"
!if $(DEVICE_MODEL) == 0
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"Xiaomi 17 Max"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"byron"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"2605EPN8EC"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"canoe"
!elseif $(DEVICE_MODEL) == 1
  # The same board is sold as the Xiaomi 17 Max in some markets.
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemModel|"Xiaomi 17 Max"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailModel|"byron"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemRetailSku|"2605EPN8EC"
  gSiliciumPkgTokenSpaceGuid.PcdSmbiosSystemBoardModel|"canoe"
!endif

  #
  # Simple Frame Buffer
  #
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferWidth|1200
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferHeight|2608
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferColorDepth|32

  #
  # Platform PEI
  #
  gQcomPkgTokenSpaceGuid.PcdPlatformType|"LA"

!if $(TARGET) == DEBUG
  # Print only errors so SEC/DiagDxe/ASSERT diagnostics fit cleanly on one screen.
  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000000
  gSiliciumPkgTokenSpaceGuid.PcdFrameBufferDelay|0
!endif

[LibraryClasses]
  #
  # SEC Libraries
  #
  PlatformSecLib|byronPkg/Library/PlatformSecLib/PlatformSecLib.inf

  #
  # Memory Libraries
  #
  MemoryMapLib|byronPkg/Library/MemoryMapLib/MemoryMapLib.inf

  #
  # QCOM Libraries
  #
  ConfigurationMapLib|byronPkg/Library/ConfigurationMapLib/ConfigurationMapLib.inf

  # SM8850 DDRInfoDxe exposes protocol revision 0x80000 with shifted vtable
  # slots vs QcomPkg's rev 0x70000 EFIDDRGetConfig.h (GetDDRFreq slot calls
  # GetDDRFreqTable and overflows a 4-byte stack variable by 132 bytes).
  SmBiosTableLib|SiliciumNullPkg/Library/SmBiosTableLibNull/SmBiosTableLibNull.inf

[Components]
!if $(TARGET) == DEBUG
  byronPkg/Drivers/DiagDxe/DiagDxe.inf
!endif
  byronPkg/Drivers/KernelInterruptBridgeDxe/KernelInterruptBridgeDxe.inf
  byronPkg/Drivers/SpmiGuardDxe/SpmiGuardDxe.inf

  #
  # ACPI Tables
  #
  #byron/AcpiTables.inf
