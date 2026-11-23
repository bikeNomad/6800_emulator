/**
 * MC6800 E Clock Generation Implementation
 */

#include "clock.h"
#include "cpu_state.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include <stdio.h>

// PIO instance and state machine
static int eclock_offset;          // Internal E clock program
static int eclock_external_offset; // External E clock program
static int sync_offset;            // SYNC_SM

// Current E clock mode
static eclock_mode_t current_mode = ECLOCK_INTERNAL;

// Cycle counter (non-volatile for performance - not accessed by ISRs)
uint32_t cycle_count = 0;

// Pending cycles for fast-path accumulation (non-volatile for performance)
uint32_t pending_cycles = 0;

// Total E cycles the emulator core has spent waiting for real time
int32_t cycle_underage = 0;

// Last known PIO cycles value (cached when SM is stopped)
uint32_t last_pio_cycles = 0;

// Initialize E clock
void eclock_init(void)
{
	pio_clear_instruction_memory(ECLK_PIO);

	// Load internal E clock program (generates clock as output)
	eclock_offset = pio_add_program(ECLK_PIO, &eclock_program);
	if (eclock_offset < 0) {
		printf("Failed to add E clock program to PIO\r\n");
		return;
	}

	// Load external E clock program (counts external clock as input)
	eclock_external_offset = pio_add_program(ECLK_PIO, &eclock_external_program);
	if (eclock_external_offset < 0) {
		printf("Failed to add external E clock program to PIO\r\n");
		return;
	}

	// Load sync program
	sync_offset = pio_add_program(ECLK_PIO, &sync_program);
	if (sync_offset < 0) {
		printf("Failed to add sync program to PIO\r\n");
		return;
	}
	sync_program_init(ECLK_PIO, SYNC_SM, sync_offset, GPIO_ECLOCK, GPIO_TIMING_TEST);

	// Initialize with internal mode (default)
	current_mode = ECLOCK_INTERNAL;
	eclock_program_init(ECLK_PIO, E_SM, eclock_offset, GPIO_ECLOCK);

	// Initialize X register while stopped (sets X = 0xFFFFFFFF for countdown)
	eclock_reset_pio_counter();

	// Reset cached PIO cycles to 0
	last_pio_cycles = 0;
}

// Start E clock generation. Does nothing if it is already running (the
// counters keep going).
void __time_critical_func(eclock_start)(void)
{
	if (eclock_is_running()) {
		return;
	}
	// Restart the program at its entry point, which zeroes the cycle count
	// and starts with a full high phase (the SM may have been stopped
	// anywhere in its loop).
	uint entry = (current_mode == ECLOCK_INTERNAL)
			     ? (uint)eclock_offset + eclock_offset_entry_point
			     : (uint)eclock_external_offset + eclock_external_offset_entry_point;
	pio_sm_exec(ECLK_PIO, E_SM, pio_encode_jmp(entry));
	eclock_reset_pio_counter();
	cycle_count = 0;
	cycle_underage = 0;
	last_pio_cycles = 0;

	pio_sm_set_enabled(ECLK_PIO, E_SM, true);
}

// Wait until the cycle count reaches target. Sleeps for all but the last
// edge, then polls the counter for the last one: SYNC_SM counts edges from
// when it gets the request, so an edge that falls between reading the count
// and starting the wait makes it overshoot by one, which would put a bus
// access a cycle late.
void __time_critical_func(eclock_wait_for)(uint32_t target, int32_t ahead)
{
	if (ahead > 1) {
		eclock_wait_cycles((uint32_t)(ahead - 1));
	}
	while ((int32_t)(target - eclock_get_pio_cycles()) > 0) {
		tight_loop_contents();
	}
}

// Sleep until `cycles` more falling edges of E have passed.
void __time_critical_func(eclock_wait_cycles)(uint32_t cycles)
{
	if (!cycles) {
		return; // no cycles to wait for
	}
	pio_sm_put(ECLK_PIO, SYNC_SM, cycles - 1); // push count; SM starts counting edges
	while (pio_sm_is_rx_fifo_empty(ECLK_PIO, SYNC_SM)) {
		// Arm the IRQ right before sleeping.  The ISR immediately
		// disables it again, so only one exception fires per push.
		// If the IRQ fires in the window between the enable and WFE,
		// the ISR runs, SEVONPEND sets the event flag, and WFE returns
		// immediately — so the race is safe.
		eclock_sync_irq_arm();
		if (!pio_sm_is_rx_fifo_empty(ECLK_PIO, SYNC_SM)) {
			break; // recheck after arm
		}
		__wfe(); // sleep until SEVONPEND + ISR wake
	}
	(void)pio_sm_get(ECLK_PIO, SYNC_SM); // drain FIFO (deasserts IRQ source)
}

// Stop E clock generation
bool __time_critical_func(eclock_stop)(void)
{
	if (!eclock_is_running()) {
		return false; // already stopped
	}
	// Cache current PIO cycles before stopping (non-blocking)
	last_pio_cycles = eclock_get_pio_cycles(); // Update last_pio_cycles
	// Disable PIO state machine
	pio_sm_set_enabled(ECLK_PIO, E_SM, false);
	// Only force low in internal mode (when we control the pin)
	if (current_mode == ECLOCK_INTERNAL) {
		eclock_force_low();
	}
	return true;
}

// Get current E clock mode
eclock_mode_t eclock_get_mode(void)
{
	return current_mode;
}

// Set E clock mode (internal or external)
// Must be called when E clock is stopped
void eclock_set_mode(eclock_mode_t mode)
{
	if (eclock_is_running()) {
		printf("Error: Cannot change E clock mode while running\r\n");
		return;
	}

	if (mode == current_mode) {
		return; // Already in requested mode
	}

	current_mode = mode;

	if (mode == ECLOCK_INTERNAL) {
		// Reinitialize for internal clock generation (output)
		eclock_program_init(ECLK_PIO, E_SM, eclock_offset, GPIO_ECLOCK);
	} else {
		// Initialize for external clock counting (input on GPIO_ECLOCK_IN)
		// Mirrors clock to GPIO_ECLOCK for bus_cycle PIO
		eclock_external_program_init(ECLK_PIO, E_SM, eclock_external_offset, GPIO_ECLOCK,
					     GPIO_ECLOCK_IN);
	}
	// Sync program always uses GPIO_ECLOCK so it stays synchronized with bus_cycle PIO
	sync_program_init(ECLK_PIO, SYNC_SM, sync_offset, GPIO_ECLOCK, GPIO_TIMING_TEST);

	// Reset the cycle counter
	eclock_reset_pio_counter();
	last_pio_cycles = 0;
}

// Auto-detect external E clock at startup
// Returns true if external clock detected, false if using internal
bool eclock_auto_detect(void)
{
	// Detection parameters
	const uint32_t detection_window_us = 100; // 100µs window
	const uint32_t min_cycles_threshold = 10; // Minimum cycles to consider valid

	// Ensure we start stopped
	if (eclock_is_running()) {
		eclock_stop();
	}

	// Configure for external clock detection
	eclock_set_mode(ECLOCK_EXTERNAL);
	eclock_reset_pio_counter();

	// Start counting external clock edges
	pio_sm_set_enabled(ECLK_PIO, E_SM, true);

	// Wait for detection window
	busy_wait_us(detection_window_us);

	// Read cycle count and stop
	uint32_t cycles = eclock_get_pio_cycles();
	pio_sm_set_enabled(ECLK_PIO, E_SM, false);

	printf("External E clock detection: (%lu cycles in %luµs)\r\n", cycles,
	       detection_window_us);

	// Decide based on detected cycles
	if (cycles >= min_cycles_threshold) {
		// External clock detected - stay in external mode
		printf("External E clock detected\r\n");
		eclock_reset_pio_counter();
		return true;
	} else {
		// No external clock - switch to internal
		printf("No external E clock detected, using internal\r\n");
		eclock_set_mode(ECLOCK_INTERNAL);
		return false;
	}
}
