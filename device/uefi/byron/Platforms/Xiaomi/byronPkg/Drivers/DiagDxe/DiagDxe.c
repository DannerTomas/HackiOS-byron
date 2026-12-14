/** Early SM8850 XBL HOB, DTBExtn & Clock DT pre-check. SPDX-License-Identifier: BSD-2-Clause-Patent */
#include <Uefi.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HobLib.h>
#include <Library/UefiBootServicesTableLib.h>

typedef INT32 (EFIAPI *FDT_GET_NODE_HANDLE)(VOID *Node, CONST CHAR8 *Path);

STATIC EFI_GUID mDtbExtnGuid    = { 0x0389b776, 0x625f, 0x11eb, { 0x83, 0xbe, 0xc7, 0x41, 0xa9, 0x13, 0xde, 0x34 } };
STATIC EFI_GUID mCmdDbGuid      = { 0x1c34f691, 0xd33d, 0x4e14, { 0xb8, 0xf8, 0x32, 0xc6, 0xc0, 0x29, 0xe9, 0x5b } };
STATIC EFI_GUID mSchedHobGuid   = { 0x8EC2BD8D, 0x56D7, 0x49EF, { 0x87, 0x96, 0x63, 0x17, 0x78, 0xF8, 0xEB, 0xF8 } };
STATIC EFI_GUID mDtbExtHobGuid  = { 0x3A06E1E8, 0x61F6, 0x11EB, { 0xBB, 0xED, 0x4B, 0x47, 0x6E, 0x2F, 0xF6, 0xA7 } };

STATIC CONST CHAR8 *mClockPaths[] = {
  "/soc/clock-controllers/clock-controller@1760000",
  "/soc/clock-controllers/clock-controller@956d000",
  "/soc/clock-controllers/clock-controller@9ba2000",
  "/soc/clock-controllers/clock-controller@24f0000",
  "/soc/clock-controllers/clock-controller@100000",
  "/soc/clock-controllers/clock-controller@3d90000",
  "/soc/clock-controllers/clock-controller@3d64000",
  "/soc/clock-controllers/clock-controller@1f40000",
  "/soc/clock-controllers/clock-controller@20f0000",
  "/soc/cesta/cesta@9549e00",
  "/soc/cesta/cesta@9bcc000",
  "/soc/cesta/cesta@1d03000",
  "/soc/buttons/buttons-config",
  "/soc/usb0",
  "/soc/ufs0/Deemph_vendor_list"
};

STATIC
UINT64
ReadHobAddr (
  IN CONST EFI_GUID *Guid)
{
  EFI_HOB_GUID_TYPE *Hob = GetFirstGuidHob (Guid);
  if (Hob == NULL || GET_GUID_HOB_DATA_SIZE (Hob) < sizeof (UINT64)) {
    return 0;
  }
  return *(CONST UINT64 *)GET_GUID_HOB_DATA (Hob);
}

EFI_STATUS
EFIAPI
DiagDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS Status;
  VOID      *DtbExtn = NULL;
  VOID      *CmdDb   = NULL;
  UINT32    *XblHdr  = (UINT32 *)(UINTN)0xC6800000ULL;

  DEBUG ((EFI_D_ERROR, "[DiagDxe] XBL C6800000=%08x %08x %08x %08x\n",
          XblHdr[0], XblHdr[1], XblHdr[2], XblHdr[3]));
  DEBUG ((EFI_D_ERROR, "[DiagDxe] HobSched=%lx HobDtbExt=%lx\n",
          ReadHobAddr (&mSchedHobGuid), ReadHobAddr (&mDtbExtHobGuid)));

  {
    UINTN HitsExtHob = 0, HitsDtbProto = 0;
    EFI_PHYSICAL_ADDRESS FirstExtHob = 0, FirstDtbProto = 0;
    for (EFI_PHYSICAL_ADDRESS p = 0xC6800000ULL; p < 0xC6E00000ULL; p += 4) {
      if (CompareMem ((CONST VOID *)(UINTN)p, &mDtbExtHobGuid, 16) == 0) {
        if (HitsExtHob == 0) FirstExtHob = p;
        HitsExtHob++;
      }
      if (CompareMem ((CONST VOID *)(UINTN)p, &mDtbExtnGuid, 16) == 0) {
        if (HitsDtbProto == 0) FirstDtbProto = p;
        HitsDtbProto++;
      }
    }
    DEBUG ((EFI_D_ERROR, "[DiagDxe] Scan 3A06E1E8=%u(@%lx) 0389b776=%u(@%lx)\n",
            (UINT32)HitsExtHob, FirstExtHob, (UINT32)HitsDtbProto, FirstDtbProto));
  }

  Status = gBS->LocateProtocol (&mDtbExtnGuid, NULL, &DtbExtn);
  DEBUG ((EFI_D_ERROR, "[DiagDxe] DTBExtn=%r ptr=%p\n", Status, DtbExtn));

  Status = gBS->LocateProtocol (&mCmdDbGuid, NULL, &CmdDb);
  DEBUG ((EFI_D_ERROR, "[DiagDxe] CmdDb=%r ptr=%p\n", Status, CmdDb));

  if (DtbExtn != NULL) {
    FDT_GET_NODE_HANDLE GetNode = ((FDT_GET_NODE_HANDLE *)DtbExtn)[6];
    UINT8 NodeBuf[64];
    UINTN FailCount = 0;

    for (UINTN i = 0; i < ARRAY_SIZE (mClockPaths); i++) {
      INT32 Ret = GetNode (NodeBuf, mClockPaths[i]);
      if (Ret != 0) {
        FailCount++;
        DEBUG ((EFI_D_ERROR, "[DiagDxe] MISSING[%u]=%a ret=%d\n", (UINT32)i, mClockPaths[i], Ret));
      }
    }
    DEBUG ((EFI_D_ERROR, "[DiagDxe] Paths=%u missing=%u\n", (UINT32)ARRAY_SIZE (mClockPaths), (UINT32)FailCount));
  }

  {
    volatile CONST UINT32 *SpmiVer  = (volatile CONST UINT32 *)(UINTN)0x0C400000ULL;
    volatile CONST UINT32 *SpmiFeat = (volatile CONST UINT32 *)(UINTN)0x0C400004ULL;
    volatile CONST UINT32 *SpmiF1   = (volatile CONST UINT32 *)(UINTN)0x0C400008ULL;
    volatile CONST UINT32 *SpmiInit = (volatile CONST UINT32 *)(UINTN)0x0C427804ULL;
    volatile CONST UINT32 *SpmiCnfg = (volatile CONST UINT32 *)(UINTN)0x0C428000ULL;

    DEBUG ((
      EFI_D_ERROR,
      "[DiagDxe] SPMI ver=0x%08x feat=0x%08x f1=0x%08x init=0x%08x cnfg=0x%08x\n",
      *SpmiVer, *SpmiFeat, *SpmiF1, *SpmiInit, *SpmiCnfg
      ));

    for (UINTN i = 0; i < 8; i++) {
      UINT32 Map  = *(volatile CONST UINT32 *)(UINTN)(0x0C403000ULL + i * 4ULL);
      UINT32 Own0 = *(volatile CONST UINT32 *)(UINTN)(0x0C42A000ULL + i * 4ULL);
      UINT32 Own1 = *(volatile CONST UINT32 *)(UINTN)(0x0C43B000ULL + i * 4ULL);
      UINT32 Obs0 = *(volatile CONST UINT32 *)(UINTN)(0x0C4C0008ULL + i * 0x20ULL);
      DEBUG ((
        EFI_D_ERROR,
        "[DiagDxe] apid=%u map=0x%08x own0=0x%08x own1=0x%08x obs0=0x%08x\n",
        (UINT32)i, Map, Own0, Own1, Obs0
        ));
    }
  }

  return EFI_SUCCESS;
}
