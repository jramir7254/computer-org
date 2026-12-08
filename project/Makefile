# ---------------------------------------------------------------
# MSP430 project Makefile
#
#   include/   your .h files
#   src/       your .c files (and .s assembly files, if any)
#   build/     .o and .d files      (made automatically)
#   bin/       main.elf             (made automatically)
#
#   make         build bin/main.elf
#   make load    build, then load it onto the LaunchPad
#   make clean   delete build/ and bin/
# ---------------------------------------------------------------

# ---- Chip and tools ----
CPU = msp430g2553
CC  = msp430-elf-gcc
TI_INCLUDE = /opt/ti/msp430-gcc/include

# ---- Where the course's timer library lives ----
# Assumes this project is arch1-project2/project/ and the library is in
# arch1-project2/demos/. Change TIMER_DIR if your folder is somewhere else.
# TIMER_DIR = ../demos
# TIMER_LIB = $(TIMER_DIR)/lib/libTimer.a

# ---- Folders ----
SRC_DIR   = src
INC_DIR   = include
BUILD_DIR = build
BIN_DIR   = bin
TARGET    = $(BIN_DIR)/main.elf

# ---- Flags ----
#  -Os         optimize for size (the chip only has 16 KB of flash)
#  -MMD -MP    record which headers each .c uses, so editing a .h rebuilds the right files
#  -ffunction-sections -fdata-sections, with -Wl,--gc-sections when linking:
#              every function and table gets its own section, and the linker
#              leaves out the ones nothing uses (about 2.7 KB here: compiler
#              helper routines and library functions the game never calls),
#              which makes room for the wall textures
#  -T $(LDSCRIPT)  the chip's own linker script with three lines changed (the
#              rule below makes it):
#              - the zeroed variables (.bss) get their RAM address as their load
#                address too. The stock script gives them a load address in
#                flash, right after the copy of .data's starting values; no bytes
#                go there, but the link fails once that address would pass
#                0xFFFF, which kept the last 260 bytes of flash out of use;
#              - the info flash's region INFOD covers segments D, C and B
#                (0x1000-0x10BF, 192 bytes), not D alone: the tables main.c
#                marks INFO_FLASH go there (section .infoD), which leaves more of
#                the main flash for code. Segment A (0x10C0-0x10FF) holds the
#                chip's clock calibration and stays out of it;
#              - the heap's placeholder word (LONG(0)) goes: nothing here uses a
#                heap, and its 4 bytes of RAM go to the stack instead.
#  -Wl,-n      keeps the ELF file's own header out of the parts to load (with
#              .bss loaded in RAM, ld would map it just below .bss, at 0x104)
CFLAGS   = -mmcu=$(CPU) -Os -g -Wall -I$(INC_DIR) -I$(TI_INCLUDE) -ffunction-sections -fdata-sections
DEPFLAGS = -MMD -MP
LDSCRIPT = $(BUILD_DIR)/$(CPU).ld
LDFLAGS =  -L$(TI_INCLUDE) -Wl,--gc-sections -T $(LDSCRIPT) -Wl,-n
# LDLIBS  = -lTimer

# Which programmer mspdebug uses. Keeps your own MSPLOADER_OPTION if you set one.
MSPLOADER_OPTION ?= tilib

# ---- Find the source files ----
C_SRCS = $(wildcard $(SRC_DIR)/*.c)
S_SRCS = $(wildcard $(SRC_DIR)/*.s)
OBJS   = $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(C_SRCS)) \
         $(patsubst $(SRC_DIR)/%.s, $(BUILD_DIR)/%.o, $(S_SRCS))
DEPS   = $(OBJS:.o=.d)

# ---- Rules ----
all: $(TARGET)

# Link every .o plus libTimer into bin/main.elf
$(TARGET): $(OBJS) $(LDSCRIPT) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(LDFLAGS)  $(OBJS) -o $@

# The chip's linker script with .bss loaded at its own address and INFOD
# covering 3 segments (see LDSCRIPT above). It stops, leaving no script, if a
# line to change is not there. Made again whenever this Makefile changes.
$(LDSCRIPT): $(TI_INCLUDE)/$(CPU).ld Makefile | $(BUILD_DIR)
	sed -e 's/^  \.bss :$$/  .bss : AT(ADDR(.bss))/' \
	    -e 's|^  INFOD .*|  INFOD            : ORIGIN = 0x1000, LENGTH = 0x00C0 /* END=0x10BF: segments D, C and B, 192 bytes */|' \
	    -e '/^    LONG(0);$$/d' \
	    $< > $@.tmp
	grep -q 'AT(ADDR(.bss))' $@.tmp
	grep -q 'LENGTH = 0x00C0' $@.tmp
	! grep -q 'LONG(0)' $@.tmp
	mv $@.tmp $@

# Compile src/foo.c -> build/foo.o
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

# Assemble src/foo.s -> build/foo.o
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.s | $(BUILD_DIR)
	$(CC) -mmcu=$(CPU) -c $< -o $@

# Build and install libTimer if it isn't there yet
# $(TIMER_LIB):
# 	$(MAKE) -C $(TIMER_DIR)/timerLib install

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

# prog erases only the main flash, and flash can't be rewritten without an
# erase, so the info flash segments the tables go in (D, C and B: see LDSCRIPT
# above) are erased first. Never segment A: the chip's clock calibration.
load: $(TARGET)
	mspdebug $(MSPLOADER_OPTION) "erase segment 0x1000" "erase segment 0x1040" "erase segment 0x1080" "prog $<"

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

.PHONY: all load clean

# Pull in the header dependencies (missing on the first build, which is fine)
-include $(DEPS)
