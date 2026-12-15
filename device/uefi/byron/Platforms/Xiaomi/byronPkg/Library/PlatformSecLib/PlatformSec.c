/** SM8850 firmware handoff. SPDX-License-Identifier: BSD-2-Clause-Patent */
#include <Library/PlatformSecLib.h>
#include <Library/ArmSmmuDetachLib.h>

VOID
PlatformInitialize (
  VOID
  )
{
  // Preserve MDP/Display SMMU stream IDs (matching byron XBL DT NAMEDNODE_Display
  // and KaanapaliPkg) while detaching stale ABL SMRGs/CBs (e.g. UFS SID 0x60,
  // USB0 SID 0x40) so HALIOMMU does not create duplicate SMR entries (SMMUv2 MULTI-HIT).
  CONST UINT16 MdpStreams[] = {
    0x800, 0x801, 0x804, 0x81C,
    0x19A1, 0x19A2, 0x19A3, 0x19A4, 0x19A5, 0x19AB,
    0x2801, 0x2C01
  };

  ArmSmmuDetach (MdpStreams, ARRAY_SIZE (MdpStreams));
}
