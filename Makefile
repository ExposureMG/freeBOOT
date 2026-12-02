DEVKITXENON ?= /home/e3xp0/Projects/gxbuild/libxenon-toolchain
ifeq ($(wildcard $(DEVKITXENON)/bin/xenon-gcc),)
ifneq ($(origin DEVKITXENON),command line)
DEVKITXENON := /home/e3xp0/Projects/gxbuild/libxenon-toolchain
endif
endif
PREFIX := $(DEVKITXENON)/bin/xenon-

CC      := $(PREFIX)gcc
AS      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

BUILD_DIR := build
TARGET    := freeboot

ELF := $(BUILD_DIR)/$(TARGET).elf
BIN := $(BUILD_DIR)/$(TARGET).bin
HDR := $(BUILD_DIR)/$(TARGET).h

LDS := reboot.lds

# PowerPC 970MP, 64-bit, big-endian, VMX
ARCH_FLAGS := -m64 -mbig-endian -mhard-float -maltivec
COMMON_FLAGS := $(ARCH_FLAGS) \
	-ffreestanding \
	-fno-builtin \
	-fno-stack-protector \
	-fno-common \
	-nostdlib \
	-nostdinc \
	-O2 \
	-Wall \
	-Wextra \
	-Iinclude

CFLAGS  := $(COMMON_FLAGS) -std=gnu99
ASFLAGS := $(COMMON_FLAGS)
LDFLAGS := $(ARCH_FLAGS) -nostdlib -static -Wl,--nmagic -Wl,-T,$(LDS) -Wl,--gc-sections

# asm/startup2.S must be linked first so _start lands at the start of .text.
ASM_SRCS := asm/startup2.S asm/cache.S
C_SRCS   := src/main.c

OBJS := $(patsubst %.S,$(BUILD_DIR)/%.o,$(ASM_SRCS)) \
        $(patsubst %.c,$(BUILD_DIR)/%.o,$(C_SRCS))

.PHONY: all clean

all: $(BIN) $(HDR)

$(BUILD_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) $(LDS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@
	@$(SIZE) $@

$(BIN): $(ELF)
	$(OBJCOPY) -O binary -S --gap-fill 0x00 $< $@
	@ls -l $@

$(HDR): $(BIN)
	@python3 -c '\
	import pathlib, sys; \
	data = pathlib.Path(sys.argv[1]).read_bytes(); \
	n = len(data); \
	lines = [ \
		"#ifndef __freeboot__", \
		"#define __freeboot__", \
		"", \
		f"static unsigned int freeboot_size = 0x{n:x};", \
		f"static unsigned char freeboot[0x{n:x}] = {{", \
	]; \
	lines.extend("\t" + ", ".join(f"0x{b:02x}" for b in data[i:i+16]) + "," for i in range(0, n, 16)); \
	lines.extend(["};", "", "#endif", ""]); \
	pathlib.Path(sys.argv[2]).write_text("\n".join(lines))' $< $@

clean:
	rm -rf $(BUILD_DIR)
