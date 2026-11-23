// SPDX-License-Identifier: MIT
// Cycle-test stand-in for clock.h: just the per-instruction cycle counters.
#pragma once
#include <stdint.h>
extern uint32_t cycle_count, pending_cycles;
static inline void eclock_consume_cycles(uint8_t cycles) { pending_cycles += cycles; }
static inline void eclock_accumulate(uint32_t cycles) { pending_cycles += cycles; }
static inline void eclock_sync_instruction(void)
{
	cycle_count += pending_cycles;
	pending_cycles = 0;
}
