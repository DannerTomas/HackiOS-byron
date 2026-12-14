/* Early framebuffer diagnostics for songyuan. No libc, SIMD or MMIO discovery. */
typedef unsigned int u32;
typedef unsigned long long u64;
#include "ScreenFont.h"

#define FB_BASE 0xfc800000ULL
#define WIDTH 1200U
#define HEIGHT 2608U
#define STRIDE 1200U
#define SCALE 2U
#define MARGIN 24U
#define BG 0xff102040U
#define FG 0xffffffffU

static void sync_screen(void)
{
  __asm__ volatile("dsb sy" ::: "memory");
}

void songyuan_screen_line(const char *text, unsigned row)
{
  volatile u32 *fb = (volatile u32 *)FB_BASE;
  unsigned x = MARGIN, y = MARGIN + row * 16U * SCALE;
  if (y + 16U * SCALE > HEIGHT) return;
  for (unsigned gy = 0; gy < 16U * SCALE; ++gy)
    for (unsigned gx = MARGIN; gx < WIDTH - MARGIN; ++gx)
      fb[(y + gy) * STRIDE + gx] = BG;
  while (*text && x + 8U * SCALE <= WIDTH - MARGIN) {
    unsigned ch = (unsigned char)*text++;
    if (ch < 0x20 || ch > 0x7e) ch = '?';
    const unsigned char *glyph = font8x16[ch - 0x20];
    for (unsigned gy = 0; gy < 16; ++gy) {
      volatile u32 *line = fb + (y + gy * SCALE) * STRIDE + x;
      for (unsigned gx = 0; gx < 8; ++gx) {
        u32 color = (glyph[gy] & (0x80U >> gx)) ? FG : BG;
        line[gx * SCALE] = color;
        line[gx * SCALE + 1] = color;
        line[STRIDE + gx * SCALE] = color;
        line[STRIDE + gx * SCALE + 1] = color;
      }
    }
    x += 8U * SCALE;
  }
  sync_screen();
}

static void hex_line(const char *label, u64 value, unsigned row)
{
  char buffer[72];
  unsigned at = 0;
  while (*label && at < 48) buffer[at++] = *label++;
  buffer[at++] = ' '; buffer[at++] = '0'; buffer[at++] = 'x';
  for (int shift = 60; shift >= 0; shift -= 4) {
    unsigned digit = (unsigned)(value >> shift) & 15U;
    buffer[at++] = (char)(digit < 10 ? '0' + digit : 'A' + digit - 10);
  }
  buffer[at] = 0;
  songyuan_screen_line(buffer, row);
}

void songyuan_screen_hex(const char *label, u64 value, unsigned row)
{
  hex_line(label, value, row);
}

void songyuan_screen_thread(unsigned row)
{
  u64 thread;
  __asm__ volatile("mrs %0, tpidr_el1" : "=r"(thread));
  hex_line("TPIDR_EL1", thread, row);
}

void songyuan_screen_sec_fault(u64 type, u64 pc)
{
  u64 level, esr, far, thread;
  __asm__ volatile("mrs %0, CurrentEL" : "=r"(level));
  if (level == 8) {
    __asm__ volatile("mrs %0, esr_el2" : "=r"(esr));
    __asm__ volatile("mrs %0, far_el2" : "=r"(far));
  } else {
    __asm__ volatile("mrs %0, esr_el1" : "=r"(esr));
    __asm__ volatile("mrs %0, far_el1" : "=r"(far));
  }
  __asm__ volatile("mrs %0, tpidr_el1" : "=r"(thread));
  songyuan_screen_line("SEC EXCEPTION - XBL context diagnostic", 40);
  hex_line("Type", type, 41);
  hex_line("PC", pc, 42);
  hex_line("ESR", esr, 43);
  hex_line("FAR", far, 44);
  hex_line("TPIDR_EL1", thread, 45);
}

void songyuan_screen_start(u64 level, u64 sctlr, u64 fdt, u64 load)
{
  volatile u32 *fb = (volatile u32 *)FB_BASE;
  for (unsigned i = 0; i < STRIDE * 400U; ++i) fb[i] = BG;
  songyuan_screen_line("[0] HakiOS byron - BootShim screen log", 0);
  hex_line("[1] CurrentEL (4=EL1,8=EL2)", level, 1);
  hex_line("[2] SCTLR", sctlr, 2);
  hex_line("[3] FDT", fdt, 3);
  hex_line("Image loaded at", load, 10);
}

void songyuan_screen_sec_entry(void)
{
  songyuan_screen_line("[6] SEC assembly entry; before VFP and stack init", 6);
}

void songyuan_screen_fault(u64 esr, u64 elr, u64 far)
{
  songyuan_screen_line("EARLY EXCEPTION - retain this screen", 7);
  hex_line("ESR", esr, 8);
  hex_line("ELR", elr, 9);
  hex_line("FAR", far, 10);
}
