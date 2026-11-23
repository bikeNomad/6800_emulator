// SPDX-License-Identifier: MIT
// Host-test stand-in: the emulated CPU's accesses go to the fake memory and
// each costs one cycle (host accesses through memory_*_fast() cost none).
#pragma once
#include "memory.h"
extern uint32_t pending_cycles;
static inline uint8_t cpu_read(uint16_t address)
{
	pending_cycles++;
	return memory_read_fast(address);
}
static inline void cpu_write(uint16_t address, uint8_t data)
{
	pending_cycles++;
	memory_write_fast(address, data);
}
static inline void cpu_read_run(uint16_t address, uint8_t *buf, unsigned n)
{
	for (unsigned i = 0; i < n; i++) {
		buf[i] = cpu_read((uint16_t)(address + i));
	}
}
static inline uint16_t cpu_read16(uint16_t address)
{
	uint8_t b[2];
	cpu_read_run(address, b, 2);
	return ((uint16_t)b[0] << 8) | b[1];
}
