// SPDX-License-Identifier: MIT
// Cycle-test stand-in for cpu_mem.h: flat memory; every access is logged with
// the cycle of the instruction it happens in (1 = opcode fetch).
#pragma once
#include <stdint.h>
extern uint32_t pending_cycles;
extern uint8_t test_mem[65536];
void test_log_access(uint16_t address, char rw);
static inline uint8_t cpu_read(uint16_t address)
{
	test_log_access(address, 'R');
	pending_cycles++;
	return test_mem[address];
}
static inline void cpu_write(uint16_t address, uint8_t data)
{
	test_log_access(address, 'W');
	pending_cycles++;
	test_mem[address] = data;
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
