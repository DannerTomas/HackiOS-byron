ARCH                   = arm64
TARGET                 = aarch64-none-elf
CC                     = clang
LD                     = ld.lld
OBJCOPY                = llvm-objcopy
PYTHON                 = python3

FD_BASE               ?= 0xA7100000
FD_SIZE               ?= 0x300000
REQUIRES_KERNEL_HEADER ?= 1
PAYLOAD_BASE          ?= 0xF0000000
TEXT_OFFSET           ?= 0
IMAGE_FLAGS           ?= 0xA

ASMFLAGS = --target=$(TARGET) \
           -DFD_BASE=$(FD_BASE) \
           -DFD_SIZE=$(FD_SIZE) \
           -DREQUIRES_KERNEL_HEADER=$(REQUIRES_KERNEL_HEADER) \
           $(if $(PAYLOAD_BASE),-DPAYLOAD_BASE=$(PAYLOAD_BASE))

CFLAGS   = --target=$(TARGET) -Os -ffreestanding -fno-builtin \
           -fno-stack-protector -fno-unwind-tables \
           -fno-asynchronous-unwind-tables \
           -mgeneral-regs-only -mstrict-align

.PHONY: all screen clean

all: BootShim.elf BootShim.bin

BootShim.elf: BootShim.S
	$(CC) $(ASMFLAGS) -DSONGYUAN_SCREEN_LOG=0 -c $< -o $@

BootShim.bin: BootShim.elf
	$(OBJCOPY) -O binary $< $@

screen: BootShim-screen.elf BootShim-screen.bin

BootShim-screen.o: BootShim.S
	$(CC) $(ASMFLAGS) -DSONGYUAN_SCREEN_LOG=1 -c $< -o $@

ScreenLog.o: ScreenLog.c ScreenFont.h
	$(CC) $(CFLAGS) -c $< -o $@

BootShim-screen.elf: BootShim-screen.o ScreenLog.o ScreenLog.ld
	$(LD) -T ScreenLog.ld BootShim-screen.o ScreenLog.o -o $@

BootShim-screen.bin: BootShim-screen.elf
	$(OBJCOPY) -O binary $< $@
	@if [ "$(REQUIRES_KERNEL_HEADER)" = "1" ]; then \
		$(PYTHON) -c 'import pathlib, struct; p = pathlib.Path("$@"); d = bytearray(p.read_bytes()); struct.pack_into("<QQQ", d, 8, int("$(TEXT_OFFSET)", 0), int("$(FD_SIZE)", 0) + len(d), int("$(IMAGE_FLAGS)", 0)); p.write_bytes(d)'; \
	fi

clean:
	rm -f BootShim.elf BootShim.bin BootShim-screen.o ScreenLog.o BootShim-screen.elf BootShim-screen.bin
