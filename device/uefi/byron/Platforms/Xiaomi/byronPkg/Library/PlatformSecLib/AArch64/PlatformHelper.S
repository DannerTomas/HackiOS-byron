// Copyright (c) 2012-2013, ARM Limited.
// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <AsmMacroLib.h>

ASM_FUNC (PlatformAssemblyInitialize)
#ifndef MDEPKG_NDEBUG
  // Establish a temporary SEC stack before VFP/MMU/stack init so early
  // general-register framebuffer logging works from the first SEC instruction.
  MOV64 (x0, FixedPcdGet64 (PcdCPUCoresStackBase))
  MOV32 (x1, FixedPcdGet32 (PcdCPUCorePrimaryStackSize))
  add x0, x0, x1
  mov sp, x0
  b songyuan_screen_sec_entry
#else
  ret
#endif
