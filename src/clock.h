/*
 * SPDX-License-Identifier: MIT
 *
 * Copyright 2026 Ned Konz <ned@metamagix.tech>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/**
 * MC6800 E Clock Generation
 * Uses PIO to generate precise 0.894886 MHz E clock
 */

#pragma once

#include "board_config.h"
#include "clock.pio.h"
#include "hardware/pio.h"
#include "hardware/pio_instructions.h"
#include "hardware/structs/iobank0.h"
#include "hardware/structs/nvic.h"
#include "instructions.h"
#include "pico.h"
#include <stdbool.h>
#include <stdint.h>

// E clock mode selection
typedef enum {
	ECLOCK_INTERNAL, // PIO generates E clock (output)
	ECLOCK_EXTERNAL  // External E clock source (input)
} eclock_mode_t;

// Cycle accounting. Only the emulator core writes these while it runs (the
// host core touches them only while the emulator core is parked or stopped).
//
// Timing model: E cycle n is the real cycle that starts at the n-th falling
// edge of E after eclock_start(); eclock_get_pio_cycles() reads n. Emulated
// cycle j corresponds to real cycle j. A bus access in emulated cycle j is
// queued during real cycle j-1, and the bus PIO runs it in cycle j
// (bus_align()). Accesses to ROM/RAM shadows are invisible, so the core may
// run ahead between bus accesses, but never more than about a cycle at an
// instruction boundary (bus_sync()).
extern uint32_t cycle_count;    // emulated cycles completed by finished instructions
extern uint32_t pending_cycles; // emulated cycles so far in the current instruction
extern int32_t cycle_underage;  // total E cycles spent waiting for real time
extern uint32_t last_pio_cycles;

// Initialize E clock PIO
void eclock_init(void);

// Start E clock generation
void eclock_start(void);

// Stop E clock generation
bool eclock_stop(void);

// Get current E clock mode
eclock_mode_t eclock_get_mode(void);

// Set E clock mode (internal or external)
// Must be called when E clock is stopped
void eclock_set_mode(eclock_mode_t mode);

// Auto-detect external E clock at startup
// Returns true if external clock detected, false if using internal
bool eclock_auto_detect(void);

static inline bool eclock_is_running(void)
{
	return ECLK_PIO->ctrl & ((1 << E_SM) << PIO_CTRL_SM_ENABLE_LSB);
}

// Should only be called when E clock is stopped
static inline void eclock_force_low(void)
{
	pio_sm_exec(ECLK_PIO, E_SM, pio_encode_set(pio_pins, 0));
}

// Reset PIO cycle counter
static inline void eclock_reset_pio_counter(void)
{
	// Write 0xFFFFFFFF to X register to reset counter
	// Execute "mov x, ~null" instruction to set X = 0xFFFFFFFF
	// The invert modifier is encoded in bit 3 (0x08) of the source field
	pio_sm_exec(ECLK_PIO, E_SM, pio_encode_mov(pio_x, 0x08 | pio_null));
	// The SM republishes ~X only after the next falling edge; publish the
	// reset value now so readers don't see the old count until then.
	ECLK_PIO->rxf_putget[E_SM][0] = 0xFFFFFFFFu;
}

// Accumulate cycles without GPIO polling (inline for performance)
static inline void eclock_accumulate(uint32_t cycles)
{
	pending_cycles += cycles;
}

// Synchronize accumulated cycles at end of instruction (inline for performance)
static inline void eclock_sync_instruction(void)
{
	// Just update the cycle count without GPIO polling
	// (PIO continues to generate E-clock in background for external hardware)
	cycle_count += pending_cycles;
	pending_cycles = 0;
}

// Consume N internal cycles - fast-path: accumulate without GPIO polling
// (inline for performance)
static inline void eclock_consume_cycles(uint8_t cycles)
{
	eclock_accumulate(cycles);
}

// Get cycle count (inline for performance)
static inline uint32_t eclock_get_count(void)
{
	return cycle_count;
}

// Get accumulated cycle count for debugging (inline for performance)
static inline uint32_t eclock_get_pending(void)
{
	return pending_cycles;
}

// Enable PIO0_IRQ_0 (clearing any stale pending state first). Same as
// irq_set_enabled(PIO0_IRQ_0, true), but inline so the emulator core does not
// call into flash.
static __force_inline void eclock_sync_irq_arm(void)
{
	nvic_hw->icpr[PIO0_IRQ_0 / 32] = 1u << (PIO0_IRQ_0 % 32);
	nvic_hw->iser[PIO0_IRQ_0 / 32] = 1u << (PIO0_IRQ_0 % 32);
}

// Sleep (WFE) until `cycles` more falling edges of E have passed.
// Emulator core only (uses SYNC_SM and the PIO0_IRQ_0 wakeup).
void eclock_wait_cycles(uint32_t cycles);

// Wait until eclock_get_pio_cycles() reaches target, `ahead` cycles away.
// Emulator core only.
void eclock_wait_for(uint32_t target, int32_t ahead);

// Get real elapsed E clock cycles from PIO
static inline uint32_t eclock_get_pio_cycles(void)
{
	// Read PIO X register directly from rxf_putget register
	// The PIO program continuously updates rxfifo[0] with the X value
	// using: mov isr, x; push noblock
	// The .fifo txput directive enables rxf_putget access
	uint32_t x_value = ECLK_PIO->rxf_putget[E_SM][0];

	// Invert to get elapsed cycles (0xFFFFFFFF - x_value)
	return ~x_value;
}

// Wait until real time reaches E cycle `target` (no wait if it already has).
static __force_inline void eclock_wait_until(uint32_t target)
{
	int32_t ahead = (int32_t)(target - eclock_get_pio_cycles());
	if (ahead > 0) {
		eclock_wait_for(target, ahead);
		cycle_underage += ahead;
	}
}

// Called between instructions, before sampling interrupts: wait for the last
// cycle of the instruction just executed (cycle_count - 1). Interrupts are then
// sampled during that cycle, as on a real 6800, and a bus access in the next
// instruction's first cycle (interrupt stacking) can still be queued in time.
// When the emulator is behind it doesn't wait, and catches up because it runs
// faster than a real 6800.
static __force_inline void bus_sync(void)
{
	eclock_wait_until(cycle_count - 1);
}

// Wait until all cycles of the instructions executed so far are over (e.g.
// before stopping the E clock, so a queued bus write has finished).
static __force_inline void eclock_wait_done(void)
{
	eclock_wait_until(cycle_count);
}

// Called before queueing a bus access for the current instruction's next
// cycle (cycle_count + pending_cycles): wait for the real cycle before it, so
// the bus PIO, which starts each request at the next falling edge of E, runs
// it in the right cycle.
static __force_inline void bus_align(void)
{
	eclock_wait_until(cycle_count + pending_cycles - 1);
}

// The CPU did not run for a while although E kept going (parked for the host
// core, waiting in WAI): count that time as elapsed instead of racing to catch
// up afterwards.
static __force_inline void eclock_catch_up(void)
{
	uint32_t now = eclock_get_pio_cycles();
	if ((int32_t)(now - cycle_count) > 0) {
		cycle_count = now;
	}
}

static inline void clock_reset_counters(void)
{
	cycle_count = 0;
	pending_cycles = 0;
	cycle_underage = 0;
	last_pio_cycles = 0;
	eclock_reset_pio_counter();
#if COUNT_INSTRUCTIONS
	instruction_count_initialize();
#endif
}
