# Makefile to build 6800 emulator for BOARD_NED_SYS7
# Produces BOARD_NED_SYS7 .uf2 file in images/ directory

AS6800 ?= $(PWD)/../motorola-6800-assembler/bin/as0

.PHONY: all clean images build_ned_sys7 check-ram test-host

# Functions the emulator core runs once started; all must be in SRAM.
# fsm_run calls the state handlers and receive_event through pointers, so
# they are listed as roots too.
RAM_ROOTS = fsm_run receive_event s_resetting s_running s_halted s_loading \
	s_waiting_for_interrupt pio0_irq0_handler
CHECK_RAM ?= 1

# Output directory for .uf2 files
IMAGES_DIR = images

# Build directory
BUILD_NED_SYS7_DIR = build_ned_sys7

# System clock speed (can be overridden from command line)
# Options: 150-366 MHz (safe range for RP2350 with proper voltage)
SYS_CLOCK_MHZ ?= 366

# QSPI clock divisor (can be overridden from command line)
# Options: 1 (full speed), 2 (half speed), 3, 4, etc.
QSPI_CLOCK_DIVISOR ?= 4

# Core voltage (can be overridden from command line)
# Valid values: 0.85 0.90 0.95 1.00 1.05 1.10 1.15 1.20 1.25 1.30 1.35 1.40
#               1.50 1.60 1.65 1.70 1.80 1.90 2.00 2.35 2.50 2.65 2.80 3.00 3.15 3.30
CORE_VOLTAGE_V ?= 1.30  # Default: 1.30V

DEBUG_INTERRUPTS ?= 0

# UF2 executable name (from CMakeLists.txt)
UF2_NAME = mc6800_emulator.uf2

#	-DCMAKE_BUILD_TYPE=Debug

CMAKE_ARGS = \
	-DCMAKE_BUILD_TYPE=RelWithDebInfo \
	-DCMAKE_EXPORT_COMPILE_COMMANDS=1 \
	-DBOARD_TYPE=$(BOARD_TYPE) \
	-DSYS_CLOCK_MHZ=$(SYS_CLOCK_MHZ) \
	-DQSPI_CLOCK_DIVISOR=$(QSPI_CLOCK_DIVISOR) \
	-DCORE_VOLTAGE_V=$(CORE_VOLTAGE_V) \
	-DDEBUG_INTERRUPTS=$(DEBUG_INTERRUPTS)

C_SOURCES = $(wildcard src/*.c src/*.h)

# Default target: build ned_sys7
all: $(IMAGES_DIR) build_ned_sys7

# Create images directory
$(IMAGES_DIR):
	mkdir -p $(IMAGES_DIR)

# Build for Ned's System 7 Board
build_ned_sys7: BOARD_TYPE=BOARD_NED_SYS7 
build_ned_sys7: $(IMAGES_DIR)
	@echo "Building for $(BOARD_TYPE) (SYS: $(SYS_CLOCK_MHZ)MHz, QSPI divisor: $(QSPI_CLOCK_DIVISOR), VREG: $(CORE_VOLTAGE_V)V)..."
	mkdir -p $(BUILD_NED_SYS7_DIR)
	cd $(BUILD_NED_SYS7_DIR) && cmake .. $(CMAKE_ARGS)
	cd $(BUILD_NED_SYS7_DIR) && make V=$(V) -j$(shell nproc 2>/dev/null || echo 4)
	cp $(BUILD_NED_SYS7_DIR)/$(UF2_NAME) $(IMAGES_DIR)/BOARD_NED_SYS7.uf2
ifeq ($(CHECK_RAM),1)
	python3 tools/check_ram_hotpath.py $(BUILD_NED_SYS7_DIR)/mc6800_emulator.elf $(RAM_ROOTS)
endif
	@echo "BOARD_NED_SYS7 build complete"

# Verify the emulator core never executes from flash (also run after each build;
# disable that with CHECK_RAM=0)
check-ram:
	python3 tools/check_ram_hotpath.py $(BUILD_NED_SYS7_DIR)/mc6800_emulator.elf $(RAM_ROOTS)

# Host-side tests of the emulator control API and state machine (no hardware)
test-host:
	$(MAKE) -C tests/host
	$(MAKE) -C tests/host/cycles

# Individual board targets (for convenience)
ned_sys7: build_ned_sys7

# Clean all build directories and images
clean: clean-images
	rm -rf $(BUILD_NED_SYS7_DIR) build

# Clean images only
clean-images:
	rm -rf $(IMAGES_DIR)/BOARD_*.uf2

format-code:
	clang-format -i $(C_SOURCES)

# Generate PDF documentation from all Markdown files in doc/
doc-pdf: $(wildcard doc/*.md)
	stitchmd --unsafe -o doc/emulator_full.md doc/summary.md
	pandoc \
		--pdf-engine=weasyprint \
		--variable title="MC6800 Emulator Documentation" \
		--variable author="Ned Konz <ned@metamagix.tech>" \
		--css=doc/pdf-styles.css \
		--variable toc=true \
		--variable toc-depth=2 \
		--resource-path=doc:. \
		--reference-links \
		doc/emulator_full.md -o doc/mc6800_emulator_docs.pdf
	@echo "Documentation PDF generated: mc6800_emulator_docs.pdf"


# Help target
help:
	@echo "Available targets:"
	@echo "  all          - Build for BOARD_NED_SYS7 (default)"
	@echo "  build_ned_sys7 - Build for BOARD_NED_SYS7"
	@echo "  ned_sys7     - Alias for build_ned_sys7"
	@echo "  doc-pdf      - Generate PDF documentation from Markdown files"
	@echo "  clean        - Remove all build directories and images"
	@echo "  clean-images - Remove only images directory"
	@echo "  micropython-pio - Copy Micropython code to board"
	@echo "  format-code  - Run clang-format on all source files"
	@echo "  check-ram    - Verify the emulator core's code paths are all in SRAM"
	@echo "  test-host    - Run host-side tests (emulator API, instruction bus-cycle timing; no hardware)"
	@echo "  help         - Show this help"
	@echo ""
	@echo "Build options:"
	@echo "  CHECK_RAM=0          - Skip the post-build SRAM check"
	@echo "  SYS_CLOCK_MHZ=N      - Set system clock speed in MHz (default: 266)"
	@echo "                         Safe range: 150-300 MHz (RP2350 with proper voltage)"
	@echo "                         Use: make SYS_CLOCK_MHZ=250"
	@echo "  QSPI_CLOCK_DIVISOR=N - Set QSPI bus clock divisor (default: 2)"
	@echo "                         With 266MHz sys clock: 1=266MHz, 2=133MHz, 3=88MHz, 4=66MHz"
	@echo "                         Flash chip rated at 133MHz maximum"
	@echo "                         Use: make QSPI_CLOCK_DIVISOR=4"
	@echo "  CORE_VOLTAGE_V=X.XX - Set core voltage (default: 1.30)"
	@echo "                         Valid: 0.85 0.90 0.95 1.00 1.05 1.10 1.15 1.20 1.25 1.30"
	@echo "                                1.35 1.40 1.50 1.60 1.65 1.70 1.80 1.90 2.00"
	@echo "                         Use: make CORE_VOLTAGE_V=1.15"
	@echo ""
	@echo "Examples:"
	@echo "  make SYS_CLOCK_MHZ=250 QSPI_CLOCK_DIVISOR=2  # 250MHz sys, 125MHz QSPI"
	@echo "  make CORE_VOLTAGE_V=1.15                       # lower voltage"
	@echo ""
	@echo "Output files will be placed in $(IMAGES_DIR)/"
	@echo "  - $(IMAGES_DIR)/BOARD_NED_SYS7.uf2"

micropython-pio:
	mpremote cp micropython/board_config.py :
	mpremote cp micropython/bus_cycle_pio.py :
	mpremote cp micropython/clock_pio.py :
	mpremote cp micropython/sm_helpers.py :
	mpremote cp micropython/pio_bus_access.py :
	mpremote cp micropython/fingerprint.py :
	mpremote cp micropython/pia_tester.py :
	mpremote cp micropython/modbus_crc16.py :

%.s19: %.asm
	$(AS6800) $< -l > $(subst .asm,.lst,$<)

%.hex: %.s19
	arm-none-eabi-objcopy -I srec -O ihex $< $@
