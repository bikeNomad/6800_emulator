# SPDX-License-Identifier: MIT
#
# Host-side check of the cycle each instruction's memory accesses fall on,
# against the MC6802/6808 datasheet (Table 8). No Pico SDK needed.
#
#   make        build and run
#   make clean

SRC := ../../../src
BUILD := build

REAL := instructions.c instructions.h cpu_state.h emulator.h emu_api.h emu_ring.h simple_fsm.h

CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-format \
	-fsanitize=address,undefined -I$(BUILD)
LDFLAGS := -fsanitize=address,undefined

.PHONY: all test clean
all: test

$(BUILD)/.staged: $(addprefix $(SRC)/,$(REAL)) $(shell find ../fakes fakes -type f) test_cycles.c
	rm -rf $(BUILD)
	mkdir -p $(BUILD)
	cp -R ../fakes/. $(BUILD)/
	cp -R fakes/. $(BUILD)/
	cp $(addprefix $(SRC)/,$(REAL)) $(BUILD)/
	cp test_cycles.c $(BUILD)/
	touch $@

$(BUILD)/test_cycles: $(BUILD)/.staged
	$(CC) $(CFLAGS) -o $@ $(BUILD)/instructions.c $(BUILD)/test_cycles.c $(LDFLAGS)

test: $(BUILD)/test_cycles
	./$(BUILD)/test_cycles

clean:
	rm -rf $(BUILD)
