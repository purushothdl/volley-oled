# Volley: a shooter for a 128x64 OLED on the STM32F446RE (NUCLEO-F446RE).
#
#   make                build build/O2/volley.elf (and .bin, .lst, .map)
#   make flash          build and flash over SWD (probe-rs)
#   make monitor        open the serial port at 115200 baud (tio; quit with Ctrl-t q)
#   OPT=0               optimisation level (default 2)
#
# Needs arm-none-eabi-gcc, probe-rs and tio.

CC      := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
OBJDUMP := arm-none-eabi-objdump
OPT     ?= 2
BUILD   := build
NAME    := volley
CHIP    := STM32F446RE

CPU     := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
INCS    := -Isrc -Isrc/game -Isrc/loop -Ilib/core -Ilib/devices -Ilib/graphics -Iboard/cmsis
CFLAGS  := $(CPU) -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
           -Wall -Wextra -g -O$(OPT) -MMD -MP -DSTM32F446xx $(INCS)
LDFLAGS := $(CPU) -T board/linker.ld -nostdlib -Wl,--gc-sections

SRCS    := $(wildcard src/*.c src/*/*.c lib/*/*.c)
OBJS    := $(patsubst %.c,$(BUILD)/O$(OPT)/%.o,$(SRCS)) $(BUILD)/O$(OPT)/board/startup.o
OUT     := $(BUILD)/O$(OPT)
ELF     := $(OUT)/$(NAME).elf

PORT    ?= $(firstword $(wildcard /dev/tty.usbmodem*))

.PHONY: all flash monitor clean
all: $(ELF)

# Everything goes in a folder per -O level, so switching level rebuilds it.
$(BUILD)/O$(OPT)/%.o: %.c
	@mkdir -p $(dir $@)
	@printf '  CC      %s\n' "$<"
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/O$(OPT)/board/startup.o: board/startup.s
	@mkdir -p $(dir $@)
	@$(CC) $(CPU) -c $< -o $@

$(ELF): $(OBJS) board/linker.ld
	@$(CC) $(LDFLAGS) -Wl,-Map=$(OUT)/$(NAME).map $(OBJS) -o $@
	@$(OBJCOPY) -O binary $@ $(OUT)/$(NAME).bin
	@$(OBJDUMP) -d -S $@ > $(OUT)/$(NAME).lst
	@printf '  BIN     %s\n' "$(NAME).bin  (-O$(OPT))"

flash: $(ELF)
	@probe-rs download --chip $(CHIP) --protocol swd --connect-under-reset \
		--verify --reset --disable-progressbars $(ELF)

monitor:
	@test -n "$(PORT)" || { echo "no /dev/tty.usbmodem* found: is the board plugged in?"; exit 1; }
	@tio -b 115200 $(PORT); rc=$$?; stty sane 2>/dev/null; exit $$rc

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
