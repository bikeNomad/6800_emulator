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
 * Memory accesses made by the emulated CPU (emulator core only).
 *
 * Each access is one E cycle of the current instruction:
 *   - ROM/RAM pages: served from the shadow copies, inline; the cycle is
 *     only counted (pending_cycles).
 *   - Unmapped pages: a real bus cycle through the bus PIO, queued so that it
 *     runs in the E cycle where a real 6800 would do it (see bus_align()),
 *     and counted like any other cycle.
 *
 * Host-core code uses memory_read_fast()/memory_write_fast() instead, which
 * do no cycle accounting.
 */

#pragma once

#include "clock.h"
#include "memory_map.h"
#include "pico.h"
#include <stdint.h>

// Unmapped (bus) accesses. Out of line: rare, and they wait for the bus.
uint8_t cpu_bus_read(uint16_t address);
void cpu_bus_write(uint16_t address, uint8_t data);
// n consecutive read cycles from address..address+n-1 (n <= 8) where at
// least one byte is unmapped: bus reads are queued ahead so they land in
// consecutive E cycles instead of waiting for each one's data.
void cpu_bus_read_run(uint16_t address, uint8_t *buf, unsigned n);

static __force_inline uint8_t cpu_read(uint16_t address)
{
	uint32_t entry = memory_map[ADDR_TO_TABLE_INDEX(address)];
	if (__builtin_expect(entry & ENTRY_UNMAPPED, 0)) {
		return cpu_bus_read(address);
	}
	pending_cycles++;
	const uint8_t *page = (const uint8_t *)(uintptr_t)(entry & ENTRY_ADDR_MASK);
	return page[ADDR_TO_TABLE_OFFSET(address)];
}

static __force_inline void cpu_write(uint16_t address, uint8_t data)
{
	uint32_t entry = memory_map[ADDR_TO_TABLE_INDEX(address)];
	if (__builtin_expect(entry & ENTRY_UNMAPPED, 0)) {
		cpu_bus_write(address, data);
		return;
	}
	pending_cycles++;
	if (entry & ENTRY_WRITABLE) { // writes to ROM take a cycle but are ignored
		uint8_t *page = (uint8_t *)(uintptr_t)(entry & ENTRY_ADDR_MASK);
		page[ADDR_TO_TABLE_OFFSET(address)] = data;
	}
}

// Read n bytes in n consecutive cycles (16-bit operands, RTS/RTI pulls).
// On a real 6800 these are back-to-back bus cycles; cpu_read() would wait for
// each read's data before queueing the next, making bus reads one cycle late.
static __force_inline void cpu_read_run(uint16_t address, uint8_t *buf, unsigned n)
{
	uint16_t last = (uint16_t)(address + n - 1);
	uint32_t first_entry = memory_map[ADDR_TO_TABLE_INDEX(address)];
	uint32_t last_entry = memory_map[ADDR_TO_TABLE_INDEX(last)];
	if (__builtin_expect((first_entry | last_entry) & ENTRY_UNMAPPED, 0)) {
		cpu_bus_read_run(address, buf, n);
		return;
	}
	for (unsigned i = 0; i < n; i++) {
		buf[i] = cpu_read((uint16_t)(address + i));
	}
}

// 16-bit read (high byte first) in two consecutive cycles
static __force_inline uint16_t cpu_read16(uint16_t address)
{
	uint8_t b[2];
	cpu_read_run(address, b, 2);
	return ((uint16_t)b[0] << 8) | b[1];
}
