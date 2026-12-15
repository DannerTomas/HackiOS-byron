#ifdef MDEPKG_NDEBUG
/*
 * In RELEASE builds, suppress early uncached framebuffer hex dumps in SEC/PEI
 * so boot goes directly to Project Silicium / xnuloader without multi-second delay.
 * DEBUG builds keep full ScreenLog diagnostics.
 */
typedef unsigned long long u64;
void songyuan_screen_line(const char *text, unsigned row) { (void)text; (void)row; }
void songyuan_screen_hex(const char *label, u64 value, unsigned row) { (void)label; (void)value; (void)row; }
void songyuan_screen_thread(unsigned row) { (void)row; }
void songyuan_screen_sec_fault(u64 type, u64 pc) { (void)type; (void)pc; }
void songyuan_screen_start(u64 level, u64 sctlr, u64 fdt, u64 load) { (void)level; (void)sctlr; (void)fdt; (void)load; }
void songyuan_screen_sec_entry(void) {}
void songyuan_screen_fault(u64 esr, u64 elr, u64 far) { (void)esr; (void)elr; (void)far; }
#else
#include "../../../../../BootShim/ScreenLog.c"
#endif
