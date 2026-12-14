// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <AsmMacroLib.h>

.global ASM_PFX(SpmiGuardProbeInsn)

//
// BOOLEAN
// EFIAPI
// SpmiGuardProbeRead32 (
//   IN  UINT64  Address,
//   OUT UINT32  *Value
//   );
//
// Executes a single 32-bit MMIO load at ASM_PFX(SpmiGuardProbeInsn).
// If the load raises a synchronous Data Abort, SpmiGuardSyncHandler matches
// ELR == &SpmiGuardProbeInsn, zeroes x2, sets the fault flag, and advances
// ELR by 4 bytes so execution resumes cleanly at the barrier below.
//
ASM_FUNC (SpmiGuardProbeRead32)
  dsb   sy
ASM_PFX(SpmiGuardProbeInsn):
  ldr   w2, [x0]
  dsb   sy
  isb
  str   w2, [x1]
  mov   w0, #1
  ret
