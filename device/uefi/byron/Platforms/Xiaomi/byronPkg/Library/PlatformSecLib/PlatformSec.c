/** SM8850 firmware handoff. SPDX-License-Identifier: BSD-2-Clause-Patent */
#include <Library/PlatformSecLib.h>

VOID
PlatformInitialize (
  VOID
  )
{
  // ABL leaves the display and Qualcomm firmware clients running.
  // ArmSmmuDetach walks every context bank and clears their TTBR/TCR before
  // DXE and peripheral drivers are ready; preserve the stock QSMMUv500 state.
}
