/* Based on Mu-Silicium & songyuan BootShim. SPDX-License-Identifier: BSD-2-Clause-Patent */
_Head:
#if SONGYUAN_SCREEN_LOG
  b     _Start
  .long 0
#else
  adr   x1, _Payload    /* Set _Payload address */
  b     _Start          /* Jump to the real code */
#endif

#if REQUIRES_KERNEL_HEADER == 1
_StackBase:
  .quad FD_BASE         /* Text Offset (overridden to 0 when packed cleanly) */

_StackSize:
#if SONGYUAN_SCREEN_LOG
  .quad 0               /* Patched after linking BootShim + ScreenLog */
#else
  .quad FD_SIZE + _Payload - _Head
#endif
  .quad 0               /* Image Flags */
  .quad 0, 0, 0         /* Reserved */
  .ascii "ARM\x64"      /* ARM64 Magic */
  .long 0               /* Reserved */
#endif

_Start:
  /* Match verified SM8850 architectural entry state: mask interrupts until
   * SEC installs vectors and use SP_ELx rather than inheriting ABL's SP_EL0. */
  msr   daifset, #0xf
  msr   spsel, #1
  isb
#if SONGYUAN_SCREEN_LOG
  mov   x19, x0
  adr   x1, _ScreenStackTop
  mov   sp, x1
  adr   x1, _ScreenVectors
  mrs   x20, CurrentEL
  cmp   x20, #8
  b.eq  1f
  msr   vbar_el1, x1
  mrs   x1, sctlr_el1
  b     2f
1:
  msr   vbar_el2, x1
  mrs   x1, sctlr_el2
2:
  isb
  mov   x0, x20
  mov   x2, x19
  adr   x3, _Head
  bl    songyuan_screen_start
  adr   x0, .Lcopy_message
  mov   x1, #4
  bl    songyuan_screen_line
  adr   x1, _Payload
#endif
  mov   x4, x1
  ldr   x5, =FD_BASE
  ldr   x6, =FD_SIZE
  cmp   x4, x5
  bne   _CopyLoop
  add   x4, x4, x6
  b     _AfterFdCopy

_CopyLoop:
  ldp   x2, x3, [x4], #16
  stp   x2, x3, [x5], #16
  subs  x6, x6, #16
  b.ne  _CopyLoop

_AfterFdCopy:
#ifdef PAYLOAD_BASE
  /* x4 points just past the FD: an optional "XNUP" payload container may follow */
  ldr   w2, [x4]
  movz  w3, #0x4E58
  movk  w3, #0x5055, lsl #16
  cmp   w2, w3
  b.ne  _NoPayload
  ldr   w6, [x4, #4]    /* Payload Size */
  add   x6, x6, #23     /* 8-byte Header + Round Up to 16 */
  and   x6, x6, #~15
  movz  x5, #(PAYLOAD_BASE >> 16), lsl #16

_PayloadLoop:
  ldp   x2, x3, [x4], #16
  stp   x2, x3, [x5], #16
  subs  x6, x6, #16
  b.ne  _PayloadLoop

_NoPayload:
#endif
  ldr   x5, =FD_BASE

_Entry:
  /* Complete FD + XNUP stores and discard stale instruction cache lines
   * before branching to FD_BASE. */
  dsb   sy
  ic    iallu
  dsb   sy
  isb
#if SONGYUAN_SCREEN_LOG
  adr   x0, .Lentry_message
  mov   x1, #5
  bl    songyuan_screen_line
  mov   x0, x19
  ldr   x5, =FD_BASE
#endif
  br    x5

_Dead:
  b     _Dead

.text
.align 4
.ltorg
#if SONGYUAN_SCREEN_LOG
  .global _Head
  .extern _Payload
  .extern _ScreenStackTop

  /* Retain early fault context on screen rather than reset-looping silently. */
  .balign 0x800
_ScreenVectors:
  .rept 16
    b _ScreenFault
    .balign 0x80
  .endr
_ScreenFault:
  msr daifset, #0xf
  msr spsel, #1
  adr x4, _ScreenStackTop
  mov sp, x4
  mrs x4, CurrentEL
  cmp x4, #8
  b.eq 3f
  mrs x0, esr_el1
  mrs x1, elr_el1
  mrs x2, far_el1
  b 4f
3:
  mrs x0, esr_el2
  mrs x1, elr_el2
  mrs x2, far_el2
4:
  bl songyuan_screen_fault
5:
  wfe
  b 5b
.section .rodata
.Lcopy_message:
  .asciz "[4] Copying firmware to 0xA7100000"
.Lentry_message:
  .asciz "[5] FD copied; cache synchronized; entering SEC"
#else
_Payload:
#endif
