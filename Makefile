# Compiler and Tools
CC = m68k-elf-gcc
AS = m68k-elf-as
LD = m68k-elf-gcc
OBJCOPY = m68k-elf-objcopy
CFLAGS = -O2 -std=c99 -ffreestanding -Iinclude

# IN_RAM param: default false, set to true to build in RAM version
IN_RAM ?= false

# Linker script and ASM source selector
ifeq ($(IN_RAM),true)
    LDSCRIPT = bios_ram.ld
    ASM_SRC = startup_ram.s
    OUT_ELF = $(BUILD_DIR)/bios_ram.elf
    OUT_BIN = $(BUILD_DIR)/bios_ram.bin
else
    LDSCRIPT = bios.ld
    ASM_SRC = startup.s
    OUT_ELF = $(BUILD_DIR)/bios.elf
    OUT_BIN = $(BUILD_DIR)/bios.bin
endif

LDFLAGS = -T $(LDSCRIPT) -e start  -lc -lgcc -Wl,-Map=output.map

# Directories
SRC_DIR = src
BUILD_DIR = build
INCLUDE_DIR = include

# Files
SRCS := $(wildcard $(SRC_DIR)/*.c) $(wildcard src/lwip/core/*.c) $(wildcard src/lwip/core/ipv4/*.c)
ASMS = $(SRC_DIR)/$(ASM_SRC)
OBJS = $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS)) \
       $(patsubst $(SRC_DIR)/%.s,$(BUILD_DIR)/%.o,$(ASMS))

# Rules
all: $(OUT_BIN)

$(OUT_BIN): $(OBJS)
	@echo "Linking with $(LDSCRIPT)..."
	$(LD) $(LDFLAGS) -o $(OUT_ELF) $^
	@echo "Creating binary $(OUT_BIN)..."
	$(OBJCOPY) -O binary $(OUT_ELF) $(OUT_BIN)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	@echo "Compiling $<..."
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.s
	@mkdir -p $(BUILD_DIR)
	@echo "Assembling $<..."
	$(AS) -o $@ $<

flash: $(OUT_BIN)
	@echo "Flashing firmware $(OUT_BIN) with minipro..."
	minipro -p SST39SF040 -s -w $(OUT_BIN)

clean:
	@echo "Cleaning up..."
	rm -rf $(BUILD_DIR)

disasm: $(OUT_BIN)
	@echo "Disassembling $(OUT_ELF)..."
	m68k-elf-objdump -D $(OUT_ELF) > $(BUILD_DIR)/bios.disasm

.PHONY: all clean disasm flash
