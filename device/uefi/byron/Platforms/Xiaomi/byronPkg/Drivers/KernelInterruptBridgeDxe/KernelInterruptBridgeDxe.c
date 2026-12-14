/** @file
  Bridge Qualcomm EFI_KERNEL_PROTOCOL->Interrupt onto UEFI ArmGicDxe.

  Stock Qualcomm DXE drivers on SM8850 prefer gEfiKernelProtocolGuid over
  gEfiSchedulerInterfaceHobGuid. Without a DXE provider, they fall back to
  XBL SEC's private interrupt table while ArmGicV3Dxe owns GICv3 IRQs, causing
  unhandled level-triggered IRQs (e.g. IPCC 0x116) to flood "Spurious GIC".

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/ArmLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/HardwareInterrupt.h>
#include <Protocol/HardwareInterrupt2.h>
#include <Protocol/EFIKernelInterface.h>

#define MAX_STD_VECTORS   1020U
#define EXT_SPI_MIN       4096U
#define EXT_SPI_COUNT     1024U
#define MAX_BRIDGE_SLOTS  (MAX_STD_VECTORS + EXT_SPI_COUNT)

STATIC_ASSERT (
  sizeof (EFI_KERNEL_PROTOCOL) == 0x60,
  "EFI_KERNEL_PROTOCOL layout mismatch"
  );

typedef struct {
  IntrHandler  Handler;
  VOID         *Arg;
  BOOLEAN      GicRegistered;
} IRQ_BRIDGE_ENTRY;

STATIC EFI_HARDWARE_INTERRUPT_PROTOCOL   *mInterrupt     = NULL;
STATIC EFI_HARDWARE_INTERRUPT2_PROTOCOL  *mInterrupt2    = NULL;
STATIC CONST InterruptIntf               *mOrigInterrupt = NULL;
STATIC EFI_KERNEL_PROTOCOL               mProxyKernel;
STATIC IRQ_BRIDGE_ENTRY                  mEntries[MAX_BRIDGE_SLOTS];

STATIC
UINTN
VectorToSlot (
  IN UINT32  Vector
  )
{
  if (Vector < MAX_STD_VECTORS) {
    return Vector;
  }

  if ((Vector >= EXT_SPI_MIN) && (Vector < (EXT_SPI_MIN + EXT_SPI_COUNT))) {
    return MAX_STD_VECTORS + (Vector - EXT_SPI_MIN);
  }

  return MAX_BRIDGE_SLOTS;
}

STATIC
BOOLEAN
IsGicValidVector (
  IN UINT32  Vector
  )
{
  EFI_HARDWARE_INTERRUPT2_TRIGGER_TYPE  TriggerType;
  EFI_STATUS                            Status;

  if (mInterrupt2 == NULL) {
    return FALSE;
  }

  // GicV3GetTriggerType validates source IDs without asserting.
  Status = mInterrupt2->GetTriggerType (
                          mInterrupt2,
                          (HARDWARE_INTERRUPT_SOURCE)Vector,
                          &TriggerType
                          );
  return !EFI_ERROR (Status);
}

STATIC
VOID
EFIAPI
BridgeGicInterruptHandler (
  IN     HARDWARE_INTERRUPT_SOURCE  Source,
  IN     EFI_SYSTEM_CONTEXT         SystemContext
  )
{
  UINTN        Slot;
  IntrHandler  Handler;
  VOID         *Arg;

  (VOID)SystemContext;

  Slot = VectorToSlot ((UINT32)Source);
  if (Slot < MAX_BRIDGE_SLOTS) {
    Handler = mEntries[Slot].Handler;
    Arg     = mEntries[Slot].Arg;
    if (Handler != NULL) {
      Handler (Arg);
      mInterrupt->EndOfInterrupt (mInterrupt, Source);
      return;
    }
  }

  DEBUG ((EFI_D_WARN, "[KernelIntBridge] Unhandled IRQ 0x%x\n", (UINT32)Source));
  if (IsGicValidVector ((UINT32)Source)) {
    mInterrupt->DisableInterruptSource (mInterrupt, Source);
    mInterrupt->EndOfInterrupt (mInterrupt, Source);
  }
}

STATIC
VOID
BridgeRegisterIntrHandler (
  IN UINT32       Vector,
  IN IntrHandler  Handler,
  IN VOID         *Arg
  )
{
  UINTN       Slot;
  BOOLEAN     IrqWasEnabled;
  EFI_STATUS  Status;

  Slot = VectorToSlot (Vector);
  if (Slot >= MAX_BRIDGE_SLOTS) {
    if (Handler != NULL) {
      DEBUG ((EFI_D_WARN, "[KernelIntBridge] Out-of-range vector 0x%x\n", Vector));
    }
    return;
  }

  if ((Handler != NULL) && !mEntries[Slot].GicRegistered && !IsGicValidVector (Vector)) {
    DEBUG ((EFI_D_WARN, "[KernelIntBridge] Invalid GIC vector 0x%x\n", Vector));
    return;
  }

  IrqWasEnabled = ArmGetInterruptState ();
  if (IrqWasEnabled) {
    ArmDisableInterrupts ();
  }

  if (Handler != NULL) {
    mEntries[Slot].Handler = Handler;
    mEntries[Slot].Arg     = Arg;

    if (!mEntries[Slot].GicRegistered) {
      Status = mInterrupt->RegisterInterruptSource (
                             mInterrupt,
                             (HARDWARE_INTERRUPT_SOURCE)Vector,
                             BridgeGicInterruptHandler
                             );
      if (!EFI_ERROR (Status)) {
        // ArmGicCommonDxe enables on register; preserve XBL's masked-until-unmask rule.
        mInterrupt->DisableInterruptSource (mInterrupt, (HARDWARE_INTERRUPT_SOURCE)Vector);
        mEntries[Slot].GicRegistered = TRUE;
      } else {
        DEBUG ((
          EFI_D_ERROR,
          "[KernelIntBridge] RegisterInterruptSource(0x%x) failed: %r\n",
          Vector,
          Status
          ));
        mEntries[Slot].Handler = NULL;
        mEntries[Slot].Arg     = NULL;
      }
    }
  } else {
    mEntries[Slot].Handler = NULL;
    mEntries[Slot].Arg     = NULL;

    if (mEntries[Slot].GicRegistered) {
      mInterrupt->DisableInterruptSource (mInterrupt, (HARDWARE_INTERRUPT_SOURCE)Vector);
      mInterrupt->RegisterInterruptSource (
                    mInterrupt,
                    (HARDWARE_INTERRUPT_SOURCE)Vector,
                    NULL
                    );
      mEntries[Slot].GicRegistered = FALSE;
    }
  }

  if (IrqWasEnabled) {
    ArmEnableInterrupts ();
  }
}

STATIC
KStatus
BridgeMaskInterrupt (
  IN UINT32  Vector
  )
{
  EFI_STATUS  Status;

  if (!IsGicValidVector (Vector)) {
    return ERR_INVALID_ARGS;
  }

  Status = mInterrupt->DisableInterruptSource (
                         mInterrupt,
                         (HARDWARE_INTERRUPT_SOURCE)Vector
                         );
  return EFI_ERROR (Status) ? ERR_NOT_VALID : NO_ERROR;
}

STATIC
KStatus
BridgeUnmaskInterrupt (
  IN UINT32  Vector
  )
{
  UINTN       Slot;
  EFI_STATUS  Status;

  Slot = VectorToSlot (Vector);
  if ((Slot >= MAX_BRIDGE_SLOTS) ||
      !mEntries[Slot].GicRegistered ||
      (mEntries[Slot].Handler == NULL))
  {
    DEBUG ((EFI_D_WARN, "[KernelIntBridge] Reject unmask of unregistered IRQ 0x%x\n", Vector));
    return ERR_NOT_CONFIGURED;
  }

  Status = mInterrupt->EnableInterruptSource (
                        mInterrupt,
                        (HARDWARE_INTERRUPT_SOURCE)Vector
                        );
  return EFI_ERROR (Status) ? ERR_NOT_VALID : NO_ERROR;
}

STATIC
KStatus
BridgeConfigureInterrupt (
  IN UINT32           Vector,
  IN enum IntrConfig  Config,
  IN VOID             *Arg
  )
{
  EFI_HARDWARE_INTERRUPT2_TRIGGER_TYPE  TriggerType;
  EFI_STATUS                            Status;

  (VOID)Arg;

  if ((Config != INTR_CONFIG_NONE) && (Config != INTR_CONFIG_EDGE_TRIGGER)) {
    return ERR_INVALID_ARGS;
  }

  if (!IsGicValidVector (Vector)) {
    return ERR_INVALID_ARGS;
  }

  // ArmGicCommonDxe maps ICFGR against GICD only, which is invalid for PPIs (< 32).
  if (Vector < 32U) {
    if ((mOrigInterrupt != NULL) && (mOrigInterrupt->ConfigureInterrupt != NULL)) {
      return mOrigInterrupt->ConfigureInterrupt (Vector, Config, Arg);
    }
    return NO_ERROR;
  }

  TriggerType = (Config == INTR_CONFIG_EDGE_TRIGGER)
    ? EFI_HARDWARE_INTERRUPT2_TRIGGER_EDGE_RISING
    : EFI_HARDWARE_INTERRUPT2_TRIGGER_LEVEL_HIGH;

  Status = mInterrupt2->SetTriggerType (
                          mInterrupt2,
                          (HARDWARE_INTERRUPT_SOURCE)Vector,
                          TriggerType
                          );
  return EFI_ERROR (Status) ? ERR_NOT_VALID : NO_ERROR;
}

STATIC InterruptIntf  mBridgeInterruptIntf = {
  BridgeRegisterIntrHandler,
  BridgeMaskInterrupt,
  BridgeUnmaskInterrupt,
  BridgeConfigureInterrupt
};

EFI_STATUS
EFIAPI
KernelInterruptBridgeDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS                 Status;
  EFI_HOB_GUID_TYPE          *Hob;
  CONST EFI_KERNEL_PROTOCOL  *OrigKernel;
  EFI_KERNEL_PROTOCOL        *ExistingKernel;
  EFI_HANDLE                 Handle;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status = gBS->LocateProtocol (&gHardwareInterruptProtocolGuid, NULL, (VOID **)&mInterrupt);
  if (EFI_ERROR (Status) || (mInterrupt == NULL)) {
    DEBUG ((EFI_D_ERROR, "[KernelIntBridge] Missing HardwareInterrupt: %r\n", Status));
    return EFI_NOT_READY;
  }

  Status = gBS->LocateProtocol (&gHardwareInterrupt2ProtocolGuid, NULL, (VOID **)&mInterrupt2);
  if (EFI_ERROR (Status) || (mInterrupt2 == NULL)) {
    DEBUG ((EFI_D_ERROR, "[KernelIntBridge] Missing HardwareInterrupt2: %r\n", Status));
    return EFI_NOT_READY;
  }

  ExistingKernel = NULL;
  Status = gBS->LocateProtocol (&gEfiKernelProtocolGuid, NULL, (VOID **)&ExistingKernel);
  if (!EFI_ERROR (Status)) {
    DEBUG ((EFI_D_WARN, "[KernelIntBridge] gEfiKernelProtocolGuid already installed at %p\n", ExistingKernel));
    return EFI_ALREADY_STARTED;
  }

  Hob = GetFirstGuidHob (&gEfiSchedulerInterfaceHobGuid);
  if ((Hob == NULL) || (GET_GUID_HOB_DATA_SIZE (Hob) < sizeof (UINT64))) {
    DEBUG ((EFI_D_ERROR, "[KernelIntBridge] SchedulerInterface HOB missing or invalid\n"));
    return EFI_NOT_FOUND;
  }

  OrigKernel = (CONST EFI_KERNEL_PROTOCOL *)(UINTN)*(CONST UINT64 *)GET_GUID_HOB_DATA (Hob);
  if (OrigKernel == NULL) {
    DEBUG ((EFI_D_ERROR, "[KernelIntBridge] SchedulerInterface HOB pointer is NULL\n"));
    return EFI_NOT_FOUND;
  }

  ZeroMem (mEntries, sizeof (mEntries));
  CopyMem (&mProxyKernel, OrigKernel, sizeof (mProxyKernel));
  mOrigInterrupt        = OrigKernel->Interrupt;
  mProxyKernel.Interrupt = &mBridgeInterruptIntf;

  Handle = NULL;
  Status = gBS->InstallMultipleProtocolInterfaces (
                  &Handle,
                  &gEfiKernelProtocolGuid,
                  &mProxyKernel,
                  NULL
                  );
  if (EFI_ERROR (Status)) {
    DEBUG ((EFI_D_ERROR, "[KernelIntBridge] InstallProtocol failed: %r\n", Status));
    return Status;
  }

  DEBUG ((
    EFI_D_INFO,
    "[KernelIntBridge] Installed gEfiKernelProtocolGuid (Version=0x%lx Orig=%p Proxy=%p)\n",
    mProxyKernel.Version,
    OrigKernel,
    &mProxyKernel
    ));

  return EFI_SUCCESS;
}
