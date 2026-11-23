// SPDX-License-Identifier: MIT
//
// Checks the cycle on which every MC6800 instruction makes each of its data
// memory accesses (operands, stack, vectors) against the MC6802/6808
// datasheet, Table 8 "Operations Summary" (doc/mc6808.pdf pp. 17-21), and its
// total cycle count. Bus accesses are now placed on exactly the cycle the
// emulator counts them in, so the order of internal cycles within an
// instruction is visible on the bus.
//
// Instruction-stream fetches (opcode and operand bytes) are not checked: they
// come from ROM and never reach the bus.

#include "cpu_mem.h"
#include "cpu_state.h"
#include "instructions.h"
#include <stdio.h>
#include <string.h>

uint32_t cycle_count, pending_cycles;
uint8_t test_mem[65536];
cpu_state_t cpu;

// Stubs for things instructions.c can reach that don't matter here
void led_all_off(void) {}

#define MAX_ACC 16
typedef struct {
	uint8_t cycle; // 1 = opcode fetch
	char rw;
	uint16_t addr;
} access_t;

static access_t got[MAX_ACC];
static int n_got;

enum { PC0 = 0x8000, OP1 = 0x40, OP2 = 0x50, X0 = 0x0300, SP0 = 0x01F0 };
#define EA_DIR OP1
#define EA_EXT ((OP1 << 8) | OP2)
#define EA_IND (X0 + OP1)

void test_log_access(uint16_t address, char rw)
{
	if (address >= PC0 && address <= PC0 + 2 && rw == 'R') {
		return; // instruction stream
	}
	if (n_got < MAX_ACC) {
		got[n_got++] = (access_t){(uint8_t)(pending_cycles + 1), rw, address};
	}
}

typedef struct {
	int cycles;
	int n;
	access_t acc[MAX_ACC];
} expect_t;

static void add(expect_t *e, int cycle, char rw, uint16_t addr)
{
	e->acc[e->n++] = (access_t){(uint8_t)cycle, rw, addr};
}

static void stack_writes(expect_t *e, int first_cycle, int count)
{
	for (int i = 0; i < count; i++) {
		add(e, first_cycle + i, 'W', (uint16_t)(SP0 - i));
	}
}

// Datasheet Table 8, by addressing mode and instruction group.
// Returns false for opcodes that don't exist on the 6800.
static bool expected(uint8_t op, expect_t *e)
{
	memset(e, 0, sizeof *e);
	uint8_t hi = op >> 4, lo = op & 0x0F;

	if (hi >= 0x8) { // accumulator / index register group
		int mode = hi & 3; // 0 IMM, 1 DIR, 2 IND, 3 EXT
		bool a_side = hi < 0xC;
		uint16_t ea = mode == 1 ? EA_DIR : mode == 2 ? EA_IND : EA_EXT;
		int ea_cycle = mode == 1 ? 3 : mode == 2 ? 5 : 4; // first cycle on EA
		bool wide_load = (lo == 0xC && a_side) || lo == 0xE; // CPX, LDS, LDX
		bool wide_store = lo == 0xF;                         // STS, STX
		if (lo == 0x3 || (lo == 0xC && !a_side) || (lo == 0xD && !(op == 0x8D || op == 0xAD || op == 0xBD)) ||
		    (lo == 0x7 && mode == 0) || (lo == 0xF && mode == 0)) {
			return false; // includes HCF ($DD), not a real instruction
		}
		if (op == 0x8D) { // BSR
			e->cycles = 8;
			stack_writes(e, 4, 2);
			return true;
		}
		if (op == 0xAD) { // JSR indexed
			e->cycles = 8;
			stack_writes(e, 4, 2);
			return true;
		}
		if (op == 0xBD) { // JSR extended
			e->cycles = 9;
			stack_writes(e, 5, 2);
			return true;
		}
		if (mode == 0) {
			e->cycles = wide_load ? 3 : 2;
			return true;
		}
		if (lo == 0x7) { // STA
			e->cycles = ea_cycle + 1;
			add(e, ea_cycle + 1, 'W', ea);
			return true;
		}
		if (wide_store) {
			e->cycles = ea_cycle + 2;
			add(e, ea_cycle + 1, 'W', ea);
			add(e, ea_cycle + 2, 'W', ea + 1);
			return true;
		}
		e->cycles = ea_cycle + (wide_load ? 1 : 0);
		add(e, ea_cycle, 'R', ea);
		if (wide_load) {
			add(e, ea_cycle + 1, 'R', ea + 1);
		}
		return true;
	}

	if (hi == 0x6 || hi == 0x7) { // read-modify-write, JMP, CLR, TST
		bool ind = hi == 0x6;
		uint16_t ea = ind ? EA_IND : EA_EXT;
		int rd = ind ? 5 : 4;
		switch (lo) {
		case 0x1: case 0x2: case 0x5: case 0xB:
			return false;
		case 0xE: // JMP
			e->cycles = ind ? 4 : 3;
			return true;
		case 0xD: // TST: read, then two cycles without VMA
			e->cycles = rd + 2;
			add(e, rd, 'R', ea);
			return true;
		default: // read, internal, write (CLR too)
			e->cycles = rd + 2;
			add(e, rd, 'R', ea);
			add(e, rd + 2, 'W', ea);
			return true;
		}
	}

	if (hi == 0x2) { // branches
		if (lo == 0x1) {
			return false;
		}
		e->cycles = 4;
		return true;
	}

	switch (op) {
	case 0x01: case 0x06: case 0x07: case 0x0A: case 0x0B: case 0x0C: case 0x0D:
	case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x16: case 0x17: case 0x19:
	case 0x1B:
		e->cycles = 2;
		return true;
	case 0x08: case 0x09: case 0x30: case 0x31: case 0x34: case 0x35:
		e->cycles = 4; // INX DEX TSX INS DES TXS
		return true;
	case 0x36: case 0x37: // PSHA PSHB
		e->cycles = 4;
		add(e, 3, 'W', SP0);
		return true;
	case 0x32: case 0x33: // PULA PULB
		e->cycles = 4;
		add(e, 4, 'R', SP0 + 1);
		return true;
	case 0x39: // RTS
		e->cycles = 5;
		add(e, 4, 'R', SP0 + 1);
		add(e, 5, 'R', SP0 + 2);
		return true;
	case 0x3B: // RTI
		e->cycles = 10;
		for (int i = 0; i < 7; i++) {
			add(e, 4 + i, 'R', SP0 + 1 + i);
		}
		return true;
	case 0x3E: // WAI
		e->cycles = 9;
		stack_writes(e, 3, 7);
		return true;
	case 0x3F: // SWI
		e->cycles = 12;
		stack_writes(e, 3, 7);
		add(e, 11, 'R', 0xFFFA);
		add(e, 12, 'R', 0xFFFB);
		return true;
	}
	if (hi == 0x4 || hi == 0x5) { // accumulator inherent ops
		switch (lo) {
		case 0x1: case 0x2: case 0x5: case 0xB: case 0xE:
			return false;
		}
		e->cycles = 2;
		return true;
	}
	return false;
}

static int failures;

static void check_opcode(uint8_t op)
{
	expect_t e;
	if (!expected(op, &e)) {
		return;
	}
	memset(test_mem, 0, sizeof test_mem);
	test_mem[PC0] = op;
	test_mem[PC0 + 1] = OP1;
	test_mem[PC0 + 2] = OP2;
	memset(&cpu, 0, sizeof cpu);
	cpu.pc = PC0;
	cpu.x = X0;
	cpu.sp = SP0;
	cpu.ccr = 0xC0;
	n_got = 0;
	cycle_count = pending_cycles = 0;

	instruction_execute();

	bool ok = !cpu.stop_requested && (int)cycle_count == e.cycles && n_got == e.n;
	for (int i = 0; ok && i < e.n; i++) {
		ok = got[i].cycle == e.acc[i].cycle && got[i].rw == e.acc[i].rw &&
		     got[i].addr == e.acc[i].addr;
	}
	if (ok) {
		return;
	}
	failures++;
	printf("  $%02X %-12s cycles %2u (want %2d)  got:", op, instruction_get_mnemonic(op),
	       (unsigned)cycle_count, e.cycles);
	for (int i = 0; i < n_got; i++) {
		printf(" %c%u@$%04X", got[i].rw, got[i].cycle, got[i].addr);
	}
	printf("  want:");
	for (int i = 0; i < e.n; i++) {
		printf(" %c%u@$%04X", e.acc[i].rw, e.acc[i].cycle, e.acc[i].addr);
	}
	printf("%s\n", cpu.stop_requested ? "  (STOPPED)" : "");
}

int main(void)
{
	printf("data access cycles vs datasheet Table 8\n");
	int checked = 0;
	for (int op = 0; op < 256; op++) {
		expect_t e;
		if (expected((uint8_t)op, &e)) {
			checked++;
		}
		check_opcode((uint8_t)op);
	}
	printf("%d opcodes checked, %d mismatched\n", checked, failures);
	return failures ? 1 : 0;
}
