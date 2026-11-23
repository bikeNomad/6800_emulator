/**
 * Debug SPI Output Implementation
 */

#include "debug_spi.h"
#include "board_config.h"
#include "cpu_state.h"
#include "hardware/gpio.h"
#include "hardware/spi.h"
#include <stdio.h>

// SPI instance
#define DEBUG_SPI_INST spi0
#define SPI_BAUDRATE   (40 * 1000 * 1000) // 40 MHz

bool debug_spi_enabled_flag = false; // Disabled by default (enable via USB "debug on")

// Queue one 16-bit frame without waiting for it to go out. At 40 MHz a
// 4-byte packet takes 0.8us and instructions take at least 2.2us, so the
// 8-entry TX FIFO never fills in practice. The RX FIFO (nothing is connected
// to MISO) is drained so it does not overrun.
static __force_inline void spi_put16_nowait(uint16_t v)
{
	spi_hw_t *hw = spi_get_hw(DEBUG_SPI_INST);
	while (!(hw->sr & SPI_SSPSR_TNF_BITS)) {
		tight_loop_contents();
	}
	hw->dr = v;
}

static __force_inline void spi_drain_rx(void)
{
	spi_hw_t *hw = spi_get_hw(DEBUG_SPI_INST);
	while (hw->sr & SPI_SSPSR_RNE_BITS) {
		(void)hw->dr;
	}
	hw->icr = SPI_SSPICR_RORIC_BITS;
}

// Initialize debug SPI
void debug_spi_init(void)
{
	// Initialize SPI
	spi_init(DEBUG_SPI_INST, SPI_BAUDRATE);
	spi_set_format(DEBUG_SPI_INST, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

	// Configure GPIO for SPI
	gpio_set_function(GPIO_SPI_SCK, GPIO_FUNC_SPI);
	gpio_set_function(GPIO_SPI_MOSI, GPIO_FUNC_SPI);
	gpio_set_function(GPIO_SPI_CS, GPIO_FUNC_SPI);

	printf("Debug SPI initialized on GPIO %d (SCK), %d (MOSI)\n", GPIO_SPI_SCK, GPIO_SPI_MOSI);
}

// Log instruction execution (called via debug_spi_log() only when enabled)
void __time_critical_func(debug_spi_log_now)(void)
{
	// 4-byte debug packet, two 16-bit frames:
	// Word 0: PC
	// Word 1: CPU CCR (low byte), reserved (high byte)
	spi_drain_rx();
	spi_put16_nowait(cpu.pc);
	spi_put16_nowait(cpu.ccr);
}

// Log external bus access (unmapped addresses)
void __time_critical_func(debug_spi_log_bus)(uint16_t address, bool is_read, uint8_t data)
{
	if (!debug_spi_enabled_flag) {
		return;
	}

	// Prepare 4-byte bus access packet:
	// Word 0: Address (16 bits)
	// Word 1: R/W bit (bit 8) + Data byte (bits 0-7)
	//   - Read:  bit 8 = 1 (0x01xx)
	//   - Write: bit 8 = 0 (0x00xx)
	uint8_t packet[4];

	packet[1] = (address >> 8) & 0xFF; // Address high byte
	packet[0] = address & 0xFF;        // Address low byte
	packet[3] = is_read ? 0x01 : 0x00; // R/W flag in high byte
	packet[2] = data;                  // Data byte in low byte

	// Send packet via SPI
	spi_drain_rx();
	spi_put16_nowait(((uint16_t)packet[1] << 8) | packet[0]);
	spi_put16_nowait(((uint16_t)packet[3] << 8) | packet[2]);
}

// Enable/disable debug output
// The pins may have been used as PC trigger outputs while the output was off
// (emu_debug_spi_enable() only allows enabling when none are), so give them
// back to the SPI block.
void debug_spi_enable(bool enable)
{
	if (enable) {
		gpio_set_function(GPIO_SPI_SCK, GPIO_FUNC_SPI);
		gpio_set_function(GPIO_SPI_MOSI, GPIO_FUNC_SPI);
		gpio_set_function(GPIO_SPI_CS, GPIO_FUNC_SPI);
	}
	debug_spi_enabled_flag = enable;
}

// Get debug output status
bool debug_spi_is_enabled(void)
{
	return debug_spi_enabled_flag;
}
