/** @file
  SM8850 SPMI XPU-fault guard DXE driver for Xiaomi 17 Max (byron).

  After stock ABL calls ExitBootServices(), TrustZone XPU locks privileged
  SPMI arbiter channel apertures (starting with Bus 0 APID 0 / PON_PBS at
  0x0C900008). Re-running stock PmicDxe.efi inside Mu-Silicium UEFI causes a
  Synchronous External Abort (ESR EC=0x25, DFSC=0x10) inside SPMI.efi when
  it reads the channel STATUS register before issuing a WriteLong.

  This driver wraps gQcomSpmiProtocolGuid in-place before PmicDxe starts.
  For each (BusId, SlaveId, PeriphId) accessed, it resolves the hardware
  GlobalApid via SPMI->GetChannel() (pure RAM lookup, no channel MMIO),
  then performs a one-time side-effect-free guarded 32-bit read of the
  channel/observer STATUS register outside any SPMI lock or TPL change.
  EL1-accessible channels execute natively; XPU-locked channels are cached
  and cleanly bypassed.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/ArmLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/Cpu.h>
#include <Protocol/DebugSupport.h>

#define SPMI_SUCCESS                  0U
#define SPMI_FAILURE_CHANNEL_NOT_OWN  0x18U

#define SPMI_CHNLS_BASE               0x0C900000ULL
#define SPMI_OBSRVR_BASE              0x0C4C0000ULL
#define SPMI_BUS0_MAX_APID            0x800U
#define SPMI_BUS1_APID_OFFSET         0x800U
#define SPMI_BUS1_MAX_APID            0x200U
#define SPMI_TOTAL_APIDS              (SPMI_BUS0_MAX_APID + SPMI_BUS1_MAX_APID)

#define APID_STATE_UNKNOWN            0U
#define APID_STATE_ACCESSIBLE         1U
#define APID_STATE_BLOCKED            2U

#define AARCH64_ESR_EC_SHIFT          26U
#define AARCH64_ESR_EC_MASK           0x3FU
#define AARCH64_ESR_EC_DATA_ABORT_EL1 0x25U

typedef struct _EFI_QCOM_SPMI_PROTOCOL EFI_QCOM_SPMI_PROTOCOL;

typedef
UINT32
(EFIAPI *SPMI_READ_LONG) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  OUT UINT8                   *Data,
  IN  UINT32                  DataLen,
  OUT UINT32                  *TotalBytesRead OPTIONAL
  );

typedef
UINT32
(EFIAPI *SPMI_WRITE_LONG) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  IN  UINT8                   *Data,
  IN  UINT32                  DataLen
  );

typedef
UINT32
(EFIAPI *SPMI_RMW_LONG) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  IN  UINT32                  Data,
  IN  UINT32                  Mask,
  OUT UINT8                   *OldValue OPTIONAL
  );

typedef
UINT32
(EFIAPI *SPMI_COMMAND) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Cmd
  );

typedef
UINT32
(EFIAPI *SPMI_INIT) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This
  );

typedef
UINT32
(EFIAPI *SPMI_GET_CHANNEL) (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  PeriphId,
  OUT UINT16                  *Apid
  );

struct _EFI_QCOM_SPMI_PROTOCOL {
  UINT64            Revision;
  SPMI_READ_LONG    ReadLong;
  SPMI_WRITE_LONG   WriteLong;
  SPMI_RMW_LONG     ReadModifyWriteLong;
  SPMI_COMMAND      Command;
  SPMI_INIT         Init;
  SPMI_GET_CHANNEL  GetChannel;
};

STATIC EFI_GUID gQcomSpmiProtocolGuid = {
  0xfa5f306b, 0xf47d, 0x4ac4, { 0xa4, 0x7d, 0x88, 0x2f, 0x82, 0x04, 0xec, 0x30 }
};

extern UINT8 SpmiGuardProbeInsn[];

BOOLEAN
EFIAPI
SpmiGuardProbeRead32 (
  IN  UINT64  Address,
  OUT UINT32  *Value
  );

STATIC EFI_CPU_ARCH_PROTOCOL  *mCpuArch                 = NULL;
STATIC SPMI_READ_LONG         mOrigReadLong             = NULL;
STATIC SPMI_WRITE_LONG        mOrigWriteLong            = NULL;
STATIC SPMI_RMW_LONG          mOrigReadModifyWriteLong  = NULL;
STATIC SPMI_GET_CHANNEL       mOrigGetChannel           = NULL;

STATIC UINT8                  mChnlState[SPMI_TOTAL_APIDS];
STATIC UINT8                  mObsState[SPMI_TOTAL_APIDS];

STATIC volatile BOOLEAN       mProbeActive              = FALSE;
STATIC volatile BOOLEAN       mProbeFaulted             = FALSE;
STATIC volatile UINT64        mProbeEsr                 = 0;
STATIC volatile UINT64        mProbeFar                 = 0;

STATIC
VOID
EFIAPI
SpmiGuardSyncHandler (
  IN     EFI_EXCEPTION_TYPE  ExceptionType,
  IN OUT EFI_SYSTEM_CONTEXT  SystemContext
  )
{
  EFI_SYSTEM_CONTEXT_AARCH64  *Ctx;
  UINT32                      Ec;

  (VOID)ExceptionType;
  Ctx = SystemContext.SystemContextAArch64;
  if (Ctx == NULL) {
    return;
  }

  Ec = (UINT32)((Ctx->ESR >> AARCH64_ESR_EC_SHIFT) & AARCH64_ESR_EC_MASK);
  if (mProbeActive &&
      (Ctx->ELR == (UINT64)(UINTN)SpmiGuardProbeInsn) &&
      (Ec == AARCH64_ESR_EC_DATA_ABORT_EL1))
  {
    mProbeFaulted = TRUE;
    mProbeEsr     = Ctx->ESR;
    mProbeFar     = Ctx->FAR;
    Ctx->X2       = 0;
    Ctx->ELR     += 4;
    return;
  }

  // Unexpected synchronous exception while handler was registered: log and halt.
  DEBUG ((
    EFI_D_ERROR,
    "[SpmiGuard] Unexpected Sync Exception ELR=0x%lx ESR=0x%lx FAR=0x%lx\n",
    Ctx->ELR,
    Ctx->ESR,
    Ctx->FAR
    ));
  ASSERT (FALSE);
  CpuDeadLoop ();
}

STATIC
BOOLEAN
SafeProbeRead32 (
  IN  UINT64  Address,
  OUT UINT32  *Value,
  OUT UINT64  *FaultEsr OPTIONAL
  )
{
  EFI_STATUS  Status;
  BOOLEAN     IrqEnabled;
  UINT32      ReadVal;
  BOOLEAN     Faulted;

  ReadVal = 0;
  if (FaultEsr != NULL) {
    *FaultEsr = 0;
  }

  if (mCpuArch == NULL) {
    return FALSE;
  }

  IrqEnabled = ArmGetInterruptState ();
  ArmDisableInterrupts ();

  Status = mCpuArch->RegisterInterruptHandler (
                       mCpuArch,
                       EXCEPT_AARCH64_SYNCHRONOUS_EXCEPTIONS,
                       SpmiGuardSyncHandler
                       );
  if (EFI_ERROR (Status)) {
    if (IrqEnabled) {
      ArmEnableInterrupts ();
    }
    DEBUG ((EFI_D_ERROR, "[SpmiGuard] RegisterInterruptHandler failed: %r\n", Status));
    return FALSE;
  }

  mProbeFaulted = FALSE;
  mProbeEsr     = 0;
  mProbeFar     = 0;
  mProbeActive  = TRUE;

  (VOID)SpmiGuardProbeRead32 (Address, &ReadVal);

  mProbeActive = FALSE;
  Faulted      = mProbeFaulted;
  if (FaultEsr != NULL) {
    *FaultEsr = mProbeEsr;
  }

  mCpuArch->RegisterInterruptHandler (
              mCpuArch,
              EXCEPT_AARCH64_SYNCHRONOUS_EXCEPTIONS,
              NULL
              );

  if (IrqEnabled) {
    ArmEnableInterrupts ();
  }

  if (Value != NULL) {
    *Value = ReadVal;
  }

  return (BOOLEAN)(!Faulted);
}

STATIC
BOOLEAN
ResolveGlobalApid (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Address,
  OUT UINT32                  *GlobalApid
  )
{
  UINT16  LocalApid;
  UINT32  Res;
  UINT32  MaxApid;
  UINT32  BaseOffset;

  if ((This == NULL) || (mOrigGetChannel == NULL) || (GlobalApid == NULL) || (BusId > 1U)) {
    return FALSE;
  }

  LocalApid = 0xFFFF;
  Res       = mOrigGetChannel (This, BusId, SlaveId, (Address >> 8) & 0xFFU, &LocalApid);
  if ((Res != SPMI_SUCCESS) && (Res != SPMI_FAILURE_CHANNEL_NOT_OWN)) {
    return FALSE;
  }

  MaxApid    = (BusId == 1U) ? SPMI_BUS1_MAX_APID : SPMI_BUS0_MAX_APID;
  BaseOffset = (BusId == 1U) ? SPMI_BUS1_APID_OFFSET : 0U;
  if (LocalApid >= MaxApid) {
    return FALSE;
  }

  *GlobalApid = BaseOffset + (UINT32)LocalApid;
  return TRUE;
}

STATIC
BOOLEAN
IsChannelWriteAccessible (
  IN  UINT32  GlobalApid,
  IN  UINT32  BusId,
  IN  UINT32  SlaveId,
  IN  UINT32  Address
  )
{
  UINT64  StatusAddr;
  UINT32  Val;
  UINT64  Esr;

  if (GlobalApid >= SPMI_TOTAL_APIDS) {
    return TRUE;
  }

  if (mChnlState[GlobalApid] != APID_STATE_UNKNOWN) {
    return (BOOLEAN)(mChnlState[GlobalApid] == APID_STATE_ACCESSIBLE);
  }

  StatusAddr = SPMI_CHNLS_BASE + ((UINT64)GlobalApid << 9) + 8ULL;
  if (SafeProbeRead32 (StatusAddr, &Val, &Esr)) {
    mChnlState[GlobalApid] = APID_STATE_ACCESSIBLE;
    return TRUE;
  }

  mChnlState[GlobalApid] = APID_STATE_BLOCKED;
  DEBUG ((
    EFI_D_ERROR,
    "[SpmiGuard] Bypass XPU-locked chnl bus=%u sid=%u addr=0x%x apid=%u @0x%lx esr=0x%lx\n",
    BusId,
    SlaveId,
    Address,
    GlobalApid,
    StatusAddr,
    Esr
    ));
  return FALSE;
}

STATIC
BOOLEAN
IsObserverReadAccessible (
  IN  UINT32  GlobalApid,
  IN  UINT32  BusId,
  IN  UINT32  SlaveId,
  IN  UINT32  Address
  )
{
  UINT64  ObsAddr;
  UINT32  Val;
  UINT64  Esr;

  if (GlobalApid >= SPMI_TOTAL_APIDS) {
    return TRUE;
  }

  if (mObsState[GlobalApid] != APID_STATE_UNKNOWN) {
    return (BOOLEAN)(mObsState[GlobalApid] == APID_STATE_ACCESSIBLE);
  }

  ObsAddr = SPMI_OBSRVR_BASE + ((UINT64)GlobalApid << 5) + 8ULL;
  if (SafeProbeRead32 (ObsAddr, &Val, &Esr)) {
    mObsState[GlobalApid] = APID_STATE_ACCESSIBLE;
    return TRUE;
  }

  mObsState[GlobalApid] = APID_STATE_BLOCKED;
  DEBUG ((
    EFI_D_ERROR,
    "[SpmiGuard] Bypass XPU-locked obs bus=%u sid=%u addr=0x%x apid=%u @0x%lx esr=0x%lx\n",
    BusId,
    SlaveId,
    Address,
    GlobalApid,
    ObsAddr,
    Esr
    ));
  return FALSE;
}

STATIC
UINT32
EFIAPI
GuardedReadLong (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  OUT UINT8                   *Data,
  IN  UINT32                  DataLen,
  OUT UINT32                  *TotalBytesRead OPTIONAL
  )
{
  UINT32  GlobalApid;

  if (ResolveGlobalApid (This, BusId, SlaveId, Address, &GlobalApid) &&
      !IsObserverReadAccessible (GlobalApid, BusId, SlaveId, Address))
  {
    if ((Data != NULL) && (DataLen > 0U)) {
      ZeroMem (Data, DataLen);
    }
    if (TotalBytesRead != NULL) {
      *TotalBytesRead = DataLen;
    }
    return SPMI_SUCCESS;
  }

  return mOrigReadLong (This, BusId, SlaveId, Priority, Address, Data, DataLen, TotalBytesRead);
}

STATIC
UINT32
EFIAPI
GuardedWriteLong (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  IN  UINT8                   *Data,
  IN  UINT32                  DataLen
  )
{
  UINT32  GlobalApid;

  if (ResolveGlobalApid (This, BusId, SlaveId, Address, &GlobalApid) &&
      !IsChannelWriteAccessible (GlobalApid, BusId, SlaveId, Address))
  {
    return SPMI_SUCCESS;
  }

  return mOrigWriteLong (This, BusId, SlaveId, Priority, Address, Data, DataLen);
}

STATIC
UINT32
EFIAPI
GuardedReadModifyWriteLong (
  IN  EFI_QCOM_SPMI_PROTOCOL  *This,
  IN  UINT32                  BusId,
  IN  UINT32                  SlaveId,
  IN  UINT32                  Priority,
  IN  UINT32                  Address,
  IN  UINT32                  Data,
  IN  UINT32                  Mask,
  OUT UINT8                   *OldValue OPTIONAL
  )
{
  UINT32  GlobalApid;
  UINT8   Cur;
  UINT32  BytesRead;

  if (ResolveGlobalApid (This, BusId, SlaveId, Address, &GlobalApid) &&
      !IsChannelWriteAccessible (GlobalApid, BusId, SlaveId, Address))
  {
    if (OldValue != NULL) {
      Cur       = 0;
      BytesRead = 0;
      (VOID)GuardedReadLong (This, BusId, SlaveId, Priority, Address, &Cur, 1U, &BytesRead);
      *OldValue = Cur;
    }
    return SPMI_SUCCESS;
  }

  return mOrigReadModifyWriteLong (This, BusId, SlaveId, Priority, Address, Data, Mask, OldValue);
}

EFI_STATUS
EFIAPI
SpmiGuardDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS              Status;
  EFI_QCOM_SPMI_PROTOCOL  *Spmi;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status = gBS->LocateProtocol (&gEfiCpuArchProtocolGuid, NULL, (VOID **)&mCpuArch);
  if (EFI_ERROR (Status) || (mCpuArch == NULL)) {
    DEBUG ((EFI_D_ERROR, "[SpmiGuard] Missing CpuArchProtocol: %r\n", Status));
    return Status;
  }

  Spmi   = NULL;
  Status = gBS->LocateProtocol (&gQcomSpmiProtocolGuid, NULL, (VOID **)&Spmi);
  if (EFI_ERROR (Status) || (Spmi == NULL)) {
    DEBUG ((EFI_D_ERROR, "[SpmiGuard] Missing QcomSpmiProtocol: %r\n", Status));
    return Status;
  }

  ZeroMem (mChnlState, sizeof (mChnlState));
  ZeroMem (mObsState, sizeof (mObsState));

  mOrigReadLong            = Spmi->ReadLong;
  mOrigWriteLong           = Spmi->WriteLong;
  mOrigReadModifyWriteLong = Spmi->ReadModifyWriteLong;
  mOrigGetChannel          = Spmi->GetChannel;

  if (mOrigReadLong != NULL) {
    Spmi->ReadLong = GuardedReadLong;
  }
  if (mOrigWriteLong != NULL) {
    Spmi->WriteLong = GuardedWriteLong;
  }
  if (mOrigReadModifyWriteLong != NULL) {
    Spmi->ReadModifyWriteLong = GuardedReadModifyWriteLong;
  }

  // Diagnostic self-test on Bus 0 APID 0..3 and Bus 1 APID 0 in DEBUG builds.
  DEBUG_CODE_BEGIN ();
  {
    UINT32  Apids[5] = { 0U, 1U, 2U, 3U, SPMI_BUS1_APID_OFFSET };
    UINT32  OkMask   = 0;
    UINT32  Val;
    UINT64  Esr;
    UINTN   Idx;

    for (Idx = 0; Idx < ARRAY_SIZE (Apids); Idx++) {
      UINT32  A    = Apids[Idx];
      UINT64  Addr = SPMI_CHNLS_BASE + ((UINT64)A << 9) + 8ULL;
      if (SafeProbeRead32 (Addr, &Val, &Esr)) {
        mChnlState[A] = APID_STATE_ACCESSIBLE;
        OkMask       |= (1U << Idx);
      } else {
        mChnlState[A] = APID_STATE_BLOCKED;
      }
    }

    DEBUG ((
      EFI_D_ERROR,
      "[SpmiGuard] Wrapped SPMI rev=0x%lx probe(0,1,2,3,b1:0) okMask=0x%x\n",
      Spmi->Revision,
      OkMask
      ));
  }
  DEBUG_CODE_END ();

  return EFI_SUCCESS;
}
