<!--
SPDX-License-Identifier: MIT

Copyright 2026 Ned Konz <ned@metamagix.tech>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
-->

# USB Commands Reference

## Overview

The MC6800 Emulator provides a comprehensive command-line interface via USB CDC (Communication Device Class). This allows you to control the emulator, load programs, inspect memory, and configure the system without requiring specialized software.

**💡 Prefer a graphical interface?** Check out the [Web Interface](Web-Interface.md) for a browser-based control panel with visual status display, one-click ROM uploads, and auto-refresh capabilities. The web interface uses these same USB commands under the hood.

**This document** covers the raw USB CDC command protocol for:

- Terminal/command-line users
- Scripting and automation
- Understanding the communication protocol
- Advanced debugging and testing

## Connection

**💡 Tip**: The [Web Interface](Web-Interface.md) (`web-interface/emulator-control.html`) provides an easier way to connect using your browser's built-in serial support - no terminal software required!

### Serial Terminal Settings

- **Baud Rate**: Any (USB CDC ignores baud rate)
- **Data Bits**: 8
- **Parity**: None
- **Stop Bits**: 1
- **Flow Control**: None
- **Line Ending**: CR or LF (auto-detected)

### Connecting

**macOS/Linux**:

```bash
# Find device
ls /dev/tty.usb*

# Connect with screen
screen /dev/tty.usbmodem14201

# Or use minicom
minicom -D /dev/tty.usbmodem14201

# Or tio
tio /dev/tty.usbmodem14201
```

**Windows**:

```
# Use PuTTY, TeraTerm, or Arduino Serial Monitor
# Port: COM3, COM4, etc. (check Device Manager)
```

**Arduino IDE**:

1. Tools → Port → Select USB Serial Device
2. Tools → Serial Monitor
3. Set line ending to "Newline"

## Command Summary

| Command | Parameters | Description |
|---------|------------|-------------|
| `help` | none | Show command list |
| `load` | (interactive) | Load Intel HEX file |
| `end` | none | Exit HEX load mode |
| `config` | none | Show memory configuration |
| `config rom` | base size | Configure ROM region |
| `config ram` | base size | Configure RAM region |
| `checksum` | addr len | Calculate checksum of memory range |
| `download` | addr len | Download memory as Intel HEX |
| `read` | addr len | Read memory |
| `write` | addr data... | Write memory |
| `status` | none | Display CPU status |
| `run` | none | Start CPU execution |
| `halt` | none | Stop CPU execution |
| `step` | [count] | Execute instructions while halted (default 1) |
| `next` | none | Step over JSR/BSR/SWI (otherwise `step 1`) |
| `until` | addr | Run until PC reaches addr |
| `regs` | none | Show CPU registers |
| `reset` | none | Reset CPU |
| `debug on` | none | Enable SPI debug output |
| `debug off` | none | Disable SPI debug output |
| `clock internal` | none | Use PIO-generated E clock (default) |
| `clock external` | none | Use external E clock input |
| `break` | addr | Set breakpoint |
| `break clear` | [addr] | Clear breakpoint(s) |
| `break list` | none | List breakpoints |
| `trig` | addr action [pin [width]] | Add a PC trigger action (GPIO set/clr/tog/pulse, count, notify) |
| `trig del` | addr action [pin] | Remove one trigger action |
| `trig clear` | [addr] | Remove trigger actions (breakpoints are kept) |
| `trig list` | none | List all PC actions, including breakpoints, with hit counts |
| `trig pins` | none | List GPIO pins usable for triggers |
| `hits` | [addr] | Show hit counts |
| `hits reset` | [addr] | Reset hit counts |
| `reg pc` | value | Set program counter |
| `reg a` | value | Set accumulator A |
| `reg b` | value | Set accumulator B |
| `reg x` | value | Set index register X |
| `reg sp` | value | Set stack pointer |
| `reg ccr` | value | Set condition code register |
| `bus_read` | addr | Read byte from hardware bus |
| `bus_write` | addr data | Write byte to hardware bus |
| `readb` | addr len | Read block from hardware bus |
| `writeb` | addr data... | Write block to hardware bus |
| `bus_info` | none | Show bus configuration |
| `map show` | none | Show memory mapping (respects decoded bits) |
| `map clear` | none | Clear all ROM mapping |
| `map program` | addr | Manually map ROM page |
| `copy_roms` | none | Copy ROM data from bus to persistent storage |
| `scan_memory` | none | Auto-detect and configure memory map |
| `verify_memory` | none | Verify memory configuration |
| `count print` | none | Print instruction execution counts and cycles |
| `count reset` | none | Reset instruction execution counts |
| `count on` | none | Enable instruction counting |
| `count off` | none | Disable instruction counting |
| `bootloader` | none | Enter UF2 bootloader |
| `boot` | none | Enter UF2 bootloader (alias) |

## Command Details

### help

Show list of available commands.

**Syntax**:

```
help
```

**Example**:

```
> help
MC6800 Emulator Commands:
  load                      - Load Intel HEX
  end                       - End Intel HEX
  config                    - Show memory configuration
  config rom <b> <s>        - Configure ROM region
  config ram <b> <s>        - Configure RAM region
  checksum <addr> <len>     - Calculate checksum of memory range
  read <addr> <len>         - Read memory
  write <addr> <data>       - Write memory
  status                    - Display CPU status
  run                       - Start CPU execution
  halt                      - Stop CPU execution
  reset                     - Reset CPU
  count print               - Print instruction execution counts
  count reset               - Reset instruction execution counts
  count on                  - Enable instruction counting
  count off                 - Disable instruction counting
  debug on/off              - Enable/disable SPI debug output
  clock internal            - Use PIO-generated E clock (default)
  clock external            - Use external E clock input
  break <addr>              - Set breakpoint at address
  break clear               - Clear all breakpoints
  break clear <addr>        - Clear specific breakpoint
  break list                - List all breakpoints
  trig <a> set|clr|tog <p>  - At PC=a, set/clear/toggle GPIO p (decimal)
  trig <a> pulse <p> [w]    - At PC=a, pulse GPIO p high for w E cycles (hex, default 1)
  trig <a> count|notify     - At PC=a, just count hits / report each hit
  trig del <a> <act> [p]    - Remove one action
  trig clear [<a>]          - Remove trig actions (all, or at a); keeps breakpoints
  trig list                 - List all PC actions with hit counts
  trig pins                 - List usable trigger pins
  hits [<a>]                - Show hit counts
  hits reset [<a>]          - Reset hit counts
  next                      - Step over JSR/BSR/SWI (else step 1)
  until <a>                 - Run until PC=a
  reg pc <val>              - Set program counter
  reg a <val>               - Set accumulator A
  reg b <val>               - Set accumulator B
  reg x <val>               - Set index register X
  reg sp <val>              - Set stack pointer
  reg ccr <val>             - Set condition code register
  bus_read <addr>           - Read byte from hardware bus
  bus_write <addr> <data>   - Write byte to hardware bus
  readb <addr> <len>        - Read block from hardware bus
  writeb <addr> <data...>   - Write block to hardware bus
  bus_info                  - Show bus configuration
  map show                  - Show memory mapping (respects decoded bits)
  map clear                 - Clear all ROM mapping
  map program <addr>        - Manually map ROM page
  copy_roms                 - Copy ROM data from bus to persistent storage
  scan_memory               - Auto-detect and configure memory map
  verify_memory             - Verify memory configuration
  bootloader                - Enter bootloader mode
  boot                      - Enter bootloader mode (alias)
  help                      - Show this help
```

### load

Load Intel HEX file (ROM or CMOS). The emulator automatically detects the data type based on addresses in the HEX file.

(Note that echo is turned off during the load)

**Syntax**:

```
load
[paste Intel HEX data]
[EOF record :00000001FF automatically detected]
```

**Address Detection**:

- Addresses `$5000-$7FFF` (or `$D000-$FFFF`) → ROM
- Addresses `$0100-$01FF` (or `$8100-$81FF`) → CMOS

**Example**:

Note that echo is turned off during the load;
the hex data is shown here for clarity.

```
> load
Ready to receive Intel HEX data. Paste file now...
:1050000086424EFFFFFFFF7E500097107E502E20D2
:1050100097107E502E2097107E502E20AA012645C0
:105020003D0E000186FF975397543D2758A75458C7
:02FFE00050008A
:00000001FF
Detected ROM data (address $5000)
Loaded 516 bytes from HEX data
Finalizing ROM load...
Writing 12288 bytes to flash at offset 0x00100000...
Flash programming complete
Flash verification OK
OK: EPROM loaded successfully
```

**Notes**:

- Paste entire HEX file at once (most terminals support this)
- EOF record (`:00000001FF`) ends loading automatically
- Checksums are verified
- Flash is automatically programmed and verified

**Common Errors**:

```
ERROR: Failed to load EPROM
```

- Check HEX file format
- Verify addresses are in valid range
- Ensure sufficient flash space

### end

Exit HEX load mode and process any accumulated data.

**Syntax**:

```
end
```

**Example**:

```
> load
Ready to receive Intel HEX data. Paste file now...
:1050000086424EFFFFFFFF7E500097107E502E20D2
:00000001FF
end
Processing HEX data...
OK: EPROM loaded successfully
```

**Notes**:

- Used to manually exit HEX load mode when EOF record is not present
- Automatically called when Intel HEX EOF record (`:00000001FF`) is detected
- Processes any data accumulated during HEX load mode

### config

Display current memory configuration.

**Syntax**:

```
config
```

**Example**:

```
> config
Memory Configuration:
  ROM: $5000-$7FFF (12288 bytes, 12KB)
  RAM: $0000-$13FF (5120 bytes, 5KB)
  RAM mirroring: $0000-$00FF <-> $1000-$10FF
  CMOS RAM: $0100-$01FF (persistent in flash)
  Unmapped addresses route to physical bus
  Debug SPI: OFF
```

### config rom

Configure ROM base address and size.

**Syntax**:

```
config rom <base_hex> <size_hex>
```

**Parameters**:

- `base_hex`: Base address in hexadecimal (without $ or 0x)
- `size_hex`: Size in hexadecimal bytes

**Example**:

```
> config rom E000 2000
ROM configured: $E000-$FFFF (8192 bytes)
OK: ROM configured at $E000, size $2000
```

**Limits**:

- Maximum ROM size: 32KB (0x8000)
- Base + size must not exceed 0xFFFF
- Changes take effect immediately

**Common Configurations**:

```
config rom 5000 3000    # 12KB at $5000 (default)
config rom E000 2000    # 8KB at $E000
config rom F000 1000    # 4KB at $F000
config rom 8000 8000    # 32KB at $8000 (max)
```

### config ram

Configure RAM base address and size.

**Syntax**:

```
config ram <base_hex> <size_hex>
```

**Parameters**:

- `base_hex`: Base address in hexadecimal
- `size_hex`: Size in hexadecimal bytes

**Example**:

```
> config ram 0000 0800
RAM configured: $0000-$07FF (2048 bytes)
OK: RAM configured at $0000, size $0800
```

**Limits**:

- Maximum RAM size: 8KB (0x2000)
- RAM is cleared when reconfigured
- CMOS region ($0100-$01FF) is always persistent (copy on write uses target's CMOS RAM for persistence)

**Common Configurations**:

```
config ram 0000 1400    # 5KB at $0000 (default)
config ram 0000 2000    # 8KB at $0000 (maximum)
config ram 0000 0400    # 1KB at $0000 (minimal)
config ram 8000 1000    # 4KB at $8000 (non-standard)
```

### checksum

Calculate checksum of a memory range. Computes the sum of all bytes in the specified range and returns the result modulo 64k (0-65535).

**Syntax**:

```
checksum <addr_hex> <len_hex>
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `len_hex`: Number of bytes to include in checksum (1-65535)

**Example**:

```
> checksum 5000 100
Checksum of $0100 bytes from $5000: $1234

> checksum 0100 4
Checksum of $0004 bytes from $0100: $01DE
```

**Notes**:

- Checksum is calculated as: `sum = 0; for each byte: sum += byte; checksum = sum & 0xFFFF`
- Useful for verifying data integrity or detecting memory corruption
- Maximum range: 65535 bytes per command
- Reads from mapped memory (ROM/RAM) or physical bus for unmapped addresses

**Algorithm**:

```c
uint32_t sum = 0;
for (uint32_t i = 0; i < length; i++) {
    uint8_t value = memory_read_fast(address + i);
    sum += value;
}
uint16_t checksum = sum & 0xFFFF;  // Modulo 64k
```

### download

Download memory contents as Intel HEX format. This command reads the specified memory range and outputs it in standard Intel HEX format, which can be saved to a file and used with EPROM programmers, assemblers, or loaded back into the emulator.

**Syntax**:

```
download <addr_hex> <len_hex>
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `len_hex`: Number of bytes to download (1-65536)

**Example**:

```
> download 5000 80
Downloading $0080 bytes from $5000 as Intel HEX:
:10500000864E7E400086FF97109710971097109755
:105010007E50001097109710971097109710971085
:105020001097109710971097109710971097109775
:105030001097109710971097109710971097109765
:105040001097109710971097109710971097109755
:105050001097109710971097109710971097109745
:105060001097109710971097109710971097109735
:105070001097109710971097109710971097109725
:00000001FF
OK: Downloaded 128 bytes
```

**Intel HEX Format**:

Each line follows the format: `:LLAAAATTDD...DDCC`

- `LL` = Byte count (16 bytes per record is standard)
- `AAAA` = Address (16-bit, big-endian)
- `TT` = Record type (00=data, 01=EOF)
- `DD...DD` = Data bytes
- `CC` = Checksum (two's complement of sum)

**Usage**:

**Save to file on macOS/Linux**:
```bash
# Capture output to file
screen -L /dev/tty.usbmodem14201
> download 5000 4000
# Press Ctrl+A, then H to save log
# File saved as screenlog.0
```

**Save using terminal redirection**:
```bash
# Using echo and capture
echo "download 5000 4000" > /dev/tty.usbmodem14201 &
cat /dev/tty.usbmodem14201 > rom_backup.hex
```

**Use with minicom**:
```bash
minicom -D /dev/tty.usbmodem14201 -C rom_backup.log
> download 5000 4000
# Exit minicom - log file contains output
```

**Notes**:

- Output can be redirected to a file and loaded back with the `load` command
- Standard format compatible with most assemblers and EPROM programmers
- Maximum range: 65536 bytes (full address space)
- Reads from mapped memory (ROM/RAM) or physical bus for unmapped addresses
- If unmapped regions are accessed, E clock is automatically started
- Each data record contains 16 bytes (standard practice)
- EOF record (`:00000001FF`) is automatically appended

**Use Cases**:

- **Backup ROM contents**: Save current ROM before loading new code
- **Extract code**: Retrieve code from emulator for analysis or archival
- **Verify uploads**: Download and compare with original to verify integrity
- **Create test files**: Generate HEX files from memory for testing
- **ROM development**: Extract modified ROM after runtime patches

**Example Workflow**:

```bash
# 1. Save current ROM
> download 5000 3000 > original_rom.hex

# 2. Load modified code
> load
[paste new HEX]

# 3. Test the code
> reset
> run

# 4. If problems occur, reload original
> load
[paste original_rom.hex contents]
```

### read

Read memory contents in hexadecimal. This will display
mapped ROM/RAM from the MCU's RAM, and unmapped areas
will be read directly from the bus.

**Syntax**:

```
read <addr_hex> <len_hex>
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `len_hex`: Number of bytes to read in hexadecimal

**Example**:

```
> read 5000 40
Reading $0040 bytes from $5000:
5000: 86 42 4E FF FF FF FF 7E 50 00 97 10 7E 50 2E 20
5010: 97 10 7E 50 2E 20 97 10 7E 50 2E 20 AA 01 26 45
5020: 3D 0E 00 01 86 FF 97 53 97 54 3D 27 58 A7 54 58
5030: 0E 00 01 86 FF 97 53 97 54 3D 27 58 A7 54 58 0E
```

**Format**:

- 16 bytes per line
- Address shown at start of each line
- Values in hexadecimal

**Maximum Length**: 256 bytes per command

**Common Uses**:

```
read 0000 100    # Read first 256 bytes of RAM
read 5000 100    # Read first 256 bytes of ROM
read 01FE 2      # Read stack pointer value
read 7FF8 8      # Read interrupt vectors
```

### write

Write data to memory.

**Syntax**:

```
write <addr_hex> <byte1_hex> [byte2_hex] ...
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `byteN_hex`: Data bytes in hexadecimal (space-separated)

**Example**:

```
> write 0100 DE AD BE EF
OK

> write 0010 42
OK

> write 1000 00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F
OK
```

**Notes**:

- Writes to ROM are ignored (no error)
- Writes to CMOS ($0100-$01FF) are written through to the target CMOS RAM.
- Can write multiple bytes in one command
- Values are truncated to 8 bits

**Common Uses**:

```
write 0100 42 55 AA FF    # Write config to CMOS
write 0010 00             # Clear a RAM location
write 2100 FF             # Write to PIA (if connected)
```

### status

Display current CPU state.

**Syntax**:

```
status
```

**Example**:

```
> status
Emulator State: s_running
CPU Status:
  PC: $F001  (LDS (IMM))
  Last: $F000  (SEI (INH))
  A:  $42
  B:  $55
  X:  $0100
  SP: $01FE
  CCR: $C0 [--NZ--]
  Running: YES
  Halted: NO
  Instructions: 12345
  Cycle Count: 98765
  PIO Cycles: 100000
  Behind: 0
  Waited: 72000
  Speed ratio: 3.56x
  Speed: 0.9999x real-time
  QSPI Bus: 133 MHz (divisor: 2)
  E Clock: running (internal)
```

`Cycle Count` is emulated E cycles (bus cycles included) and `PIO Cycles` is
real E cycles since the E clock started; `Speed` is their ratio and should be
about 1.0. `Behind` is how many cycles the emulator is behind real time right
now (normally 0). `Waited` is the total number of E cycles the emulator core
spent waiting for real time, and `Speed ratio` is how much faster than real
time the core could run (emulated cycles per real cycle spent not waiting).

`PC` is the next instruction to execute; `Last` is the instruction that was
executed most recently. When halted at a breakpoint, `PC` is the breakpoint
address (not yet executed).

`Emulator State` is one of `s_initializing`, `s_resetting`, `s_running`,
`s_waiting_for_interrupt` (after `WAI`), `s_halted` or `s_loading`.

**CCR Flags**:

- `H`: Half-carry
- `I`: Interrupt mask
- `N`: Negative
- `Z`: Zero
- `V`: Overflow
- `C`: Carry

**Running States**:

- **Running: YES, Halted: NO**: Normal execution
- **Running: NO, Halted: YES**: Stopped (use `run` to resume)
- **Running: NO, Halted: NO**: Reset but not started

### run

Start CPU execution.

**Syntax**:

```
run
```

**Example**:

```
> run
OK: CPU started
```

**Notes**:

- CPU must be halted before running
- If CPU was reset, starts from reset vector
- If CPU was halted, resumes from current PC
- No output while running (use `status` after `halt`)

**Typical Sequence**:

```
> reset
OK: CMOS saved, CPU reset

> run
OK: CPU started

[CPU executes...]

> halt
OK: CPU halted, CMOS saved

> status
CPU Status:
  PC: $5234
  ...
```

### halt

Stop CPU execution.

**Syntax**:

```
halt
```

**Example**:

```
> halt
OK: CPU halted, CMOS saved
```

Followed by the asynchronous message `CPU halted at PC=$xxxx`.

**Notes**:

- The E clock stops while halted
- CPU state preserved (PC, registers)
- Use `run` to resume execution, or `step` to execute one instruction at a time
- Use `status` or `regs` to inspect state

### step

Execute one or more instructions, then halt again. Only valid while halted.

**Syntax**:

```
step [count_hex]
```

**Example**:

```
> step
  PC=$F004 (LDX (IMM)) A=$00 B=$00 X=$0000 SP=$01FF CCR=$D0
> step 10
  PC=$F02A (BNE (REL)) A=$03 B=$00 X=$0123 SP=$01FF CCR=$D0
```

**Notes**:

- The E clock runs while stepping, so bus cycles to peripherals are real
- Pending interrupts are taken, as when running
- A step sequence stops early at a breakpoint (other than one at the starting
  PC), an unimplemented opcode, `HCF` or `/RESET`
- While in `WAI` with no interrupt pending, a step executes nothing
- `halt` or `run` cancels an unfinished step sequence

### regs

Show the CPU registers (same format as in `status`).

```
> regs
  PC: $F004  (LDX (IMM))
  Last: $F001  (LDS (IMM))
  A:  $00
  ...
```

### reset

Reset CPU to initial state.

**Syntax**:

```
reset
```

**Example**:

```
> reset
OK: CMOS saved, CPU reset
```

**Reset Actions**:

1. Clear all registers (A=0, B=0, X=0)
2. Set SP to 0x0000
3. Set CCR to 0xC4 (I flag set)
4. Read reset vector from $FFFE-$FFFF
5. Load PC with vector value
6. Set CPU to halted state

**After Reset**:

```
> status
CPU Status:
  PC: $5000      ← From reset vector
  A:  $00        ← Cleared
  B:  $00        ← Cleared
  X:  $0000      ← Cleared
  SP: $0000      ← Cleared
  CCR: $C4 [-I---C]  ← Interrupt masked
  Running: NO
  Halted: YES
```

**Note**: CPU is halted after reset. Use `run` to start execution.

### debug on

Enable SPI debug output for debugging bus transactions.

**Syntax**:

```
debug on
```

**Example**:

```
> debug on
OK: Debug SPI enabled
```

**Notes**:

- Enables detailed SPI output showing bus transactions
- Useful for debugging hardware interface issues
- May impact performance when enabled
- The SPI debug pins (GPIO 33-36, on J3) can instead be used as `trig`
  outputs, but not both at once: `debug on` fails while a `trig` action uses
  one of them (`ERROR: trig actions use GPIO 33-36; ...`). Remove those
  actions first. `debug on` gives GPIO 33-35 back to the SPI block.

### debug off

Disable SPI debug output.

**Syntax**:

```
debug off
```

**Example**:

```
> debug off
OK: Debug SPI disabled
```

**Notes**:

- Disables SPI debug output to improve performance
- Debug output is disabled by default
- While it is off, GPIO 33-36 can be used by `trig`

### clock internal

Set E clock to internal mode (PIO-generated). This is the default mode where the emulator generates the E clock signal.

**Syntax**:

```
clock internal
```

**Example**:

```
> clock internal
OK: E clock set to internal (PIO generated)
```

**Notes**:

- CPU must be halted before changing clock mode
- E clock pin (GPIO24) is configured as output
- PIO generates precise 0.894886 MHz clock (3.579545 MHz / 4)

### clock external

Set E clock to external mode (input from target system). Use this when the target system provides its own E clock.

**Syntax**:

```
clock external
```

**Example**:

```
> halt
OK: CPU halted
> clock external
OK: E clock set to external (input from target)
> run
OK: CPU started
```

**Notes**:

- CPU must be halted before changing clock mode
- External clock is read from GPIO31 (dedicated input pin)
- The external clock is mirrored to GPIO24 for internal synchronization
- Emulator synchronizes to external clock edges
- Useful for testing with real hardware clock source
- Cycle counting still works (counts external clock edges)

### E Clock Auto-Detection

At startup, the emulator automatically detects whether an external E clock is present:

1. Configures for external clock mode
2. Counts clock edges for 100µs
3. If ≥10 edges detected, stays in external mode
4. Otherwise, switches to internal mode

**UART Output Example**:

```
External E clock detection: (56 cycles in 100µs)
External E clock detected
```

or:

```
External E clock detection: (0 cycles in 100µs)
No external E clock detected, using internal
```

This allows the emulator to work with or without a target system connected without manual configuration.

### break

Set a breakpoint at the specified address.

**Syntax**:

```
break <addr_hex>
```

**Parameters**:

- `addr_hex`: Address in hexadecimal where breakpoint should be set

**Example**:

```
> break 5000
OK: Breakpoint set at $5000

> break F000
ERROR: Failed to set breakpoint at $F000 (max 64 breakpoints)
```

When the CPU reaches it:

```
CPU halted at breakpoint at PC=$5000 Prior PC=$4FFD
  PC=$5000 (LDAA (EXT)) A=$12 B=$00 X=$0200 SP=$01F0 CCR=$C4
```

**Notes**:

- Breakpoints are `break` actions in the PC action table shared with `trig`:
  at most 64 addresses (with any actions) and 128 actions in total
- The CPU halts *before* executing the instruction at the breakpoint address
- `run` or `step` from a breakpoint executes that instruction; the
  breakpoint triggers again the next time execution reaches it
- Breakpoints can be set or cleared while running
- Use `break list` to see all active breakpoints

### break clear

Clear breakpoint(s).

**Syntax**:

```
break clear [<addr_hex>]
```

**Parameters**:

- `addr_hex` (optional): Specific address to clear. If omitted, clears all breakpoints.

**Examples**:

```
> break clear 5000
OK: Breakpoint at $5000 cleared

> break clear
OK: All breakpoints cleared
```

### break list

List all currently set breakpoints.

**Syntax**:

```
break list
```

**Example**:

```
> break list
Breakpoints:
  $5000
  $6000
  $7000
```

**Notes**:

- Shows all active breakpoints
- Displays "No breakpoints set" if none are active

### next

Step over a subroutine call. Only valid while halted.

**Syntax**:

```
next
```

**Example**:

```
> next
CPU stopped at PC=$F00B
  PC=$F00B (LDAA (DIR)) A=$12 B=$00 X=$0123 SP=$01FF CCR=$D0
```

**Notes**:

- If the instruction at PC is `JSR`, `BSR` or `SWI`, the CPU runs at full
  speed until it reaches the following instruction with the same SP (so a
  recursive call reaching that address deeper on the stack does not stop it)
- Any other instruction: same as `step`
- A breakpoint, `halt`, an illegal opcode or `/RESET` stops it first and
  cancels the pending stop

### until

Run until the PC reaches an address.

**Syntax**:

```
until <addr_hex>
```

**Example**:

```
> until F123
OK: Running until $F123
CPU stopped at PC=$F123
  PC=$F123 (STAA (EXT)) A=$01 B=$00 X=$0123 SP=$01FF CCR=$D0
```

**Notes**:

- From halted, starts running; while running, just sets the stop
- Halted at `addr` already: runs until it is reached again
- Any SP matches. One `until`/`next` stop at a time; a new one replaces it
- A breakpoint, `halt`, an illegal opcode or `/RESET` stops it first and
  cancels the pending stop

### trig

Add an action that fires every time the PC reaches an address, before the
instruction there executes. The emulator keeps running (unlike `break`).

**Syntax**:

```
trig <addr_hex> set <pin>            drive GPIO pin high
trig <addr_hex> clr <pin>            drive GPIO pin low
trig <addr_hex> tog <pin>            invert GPIO pin
trig <addr_hex> pulse <pin> [width]  GPIO pin high for width E cycles, then low
trig <addr_hex> count                only count hits (see hits)
trig <addr_hex> notify               report each hit (HIT: message)
```

`addr` and `width` are hex like everywhere else; `pin` is a decimal GPIO
number. `width` is 1-FFFF E cycles (default 1; about 1.1 us each at the
standard 894.886 kHz E clock).

**Example**:

```
> trig F123 pulse 42 10
OK: $F123 pulse GPIO 42 for $10 E cycles
> trig F123 count
OK: $F123 count
> trig E000 notify
OK: $E000 notify
> trig F123 set 34
ERROR: GPIO 34 belongs to the SPI debug output; 'debug off' first
```

**Trigger pins**: GPIO 32 and 42-46 are always usable. GPIO 33-36 (the SPI
debug pins on J3) are usable while `debug off` (the default). On the REV2
board, GPIO 32 and 42-46 are not routed anywhere: they are RP2350B pads 40
and 53-57, so they need a wire soldered to the chip. GPIO 33-36 are on J3
(SPI_CS, SPI_SCK, SPI_MOSI, SPI_MISO). `trig pins` lists them. A pin becomes
an output driving low when an action first uses it; when its last action is
removed it is driven low and left an output.

**Notes**:

- Several actions can share an address: one GPIO action per pin, plus
  `count`, `notify` and a `break`. GPIO writes at one address happen in the
  order clr, set, tog, pulse
- Timing: the pin changes when the emulator reaches the instruction, within
  about one E cycle of its opcode fetch on the bus
- `pulse` ends at the first instruction boundary at or after `width` E cycles,
  so it can be up to one instruction (at most 12 E cycles) longer. Reaching the
  address again before the end restarts the pulse. A halt, reset or load ends
  it at once (the E clock stops), so single-stepping cuts pulses short.
  Pulses can't end while a command is accessing the emulator (it is parked
  for a few microseconds), so they may come out slightly longer then
- With `break` at the same address, the other actions fire once before the
  halt, and not again on `run`/`step` from there
- `notify` prints `HIT: PC=$xxxx hits=n Prior PC=$yyyy`. Only one report per
  address is outstanding at a time; hits in between show up in the count, so
  a hot address does not flood the console or crowd out halt messages
- Limits: 64 addresses, 128 actions (shared with breakpoints)
- Can be used while running

### trig del

Remove one action.

**Syntax**:

```
trig del <addr_hex> set|clr|tog|pulse <pin>
trig del <addr_hex> count|notify
```

Use `break clear <addr>` for a breakpoint.

### trig clear

Remove all trigger actions, or those at one address. Breakpoints are kept
(use `break clear`).

**Syntax**:

```
trig clear [<addr_hex>]
```

### trig list

List all PC actions, including breakpoints, one line per address with its
hit count.

```
> trig list
PC actions (4 of 128):
  $E000  hits=12         notify
  $F123  hits=3051       break pulse:42/$10 count
```

### trig pins

List the GPIO pins usable for triggers (`*` = shared with SPI debug).

```
> trig pins
Trigger pins (GPIO, decimal): 32 33* 34* 35* 36* 42 43 44 45 46
  * shared with the SPI debug output (J3); usable while 'debug off' (now off)
```

### hits

Show hit counts. Every address with any PC action (including a breakpoint)
counts how often the PC reached it; use `trig <addr> count` to count without
doing anything else.

**Syntax**:

```
hits [<addr_hex>]
hits reset [<addr_hex>]
```

**Example**:

```
> hits F123
$F123 hits=3051
> hits reset
OK: Hit counts reset
```

**Notes**:

- Counters are 32 bits and wrap
- Adding or removing actions at an address keeps its count; removing the
  last one discards it
- Not the same as `count print`/`count reset`, which profile opcodes

### reg pc

Set the program counter register.

**Syntax**:

```
reg pc <value_hex>
```

**Parameters**:

- `value_hex`: New value for PC in hexadecimal

**Example**:

```
> reg pc 5000
OK: PC set to $5000
```

**Notes**:

- Changes take effect immediately
- Use with caution when CPU is running

### reg a

Set accumulator A register.

**Syntax**:

```
reg a <value_hex>
```

**Parameters**:

- `value_hex`: New value for accumulator A (8-bit, 0x00-0xFF)

**Example**:

```
> reg a 42
OK: A set to $42
```

### reg b

Set accumulator B register.

**Syntax**:

```
reg b <value_hex>
```

**Parameters**:

- `value_hex`: New value for accumulator B (8-bit, 0x00-0xFF)

**Example**:

```
> reg b 55
OK: B set to $55
```

### reg x

Set index register X.

**Syntax**:

```
reg x <value_hex>
```

**Parameters**:

- `value_hex`: New value for index register X (16-bit)

**Example**:

```
> reg x 0100
OK: X set to $0100
```

### reg sp

Set stack pointer register.

**Syntax**:

```
reg sp <value_hex>
```

**Parameters**:

- `value_hex`: New value for stack pointer (16-bit)

**Example**:

```
> reg sp 01FE
OK: SP set to $01FE
```

**Notes**:

- Be careful when changing SP as it affects stack operations
- Typical stack range is $0100-$01FF for CMOS systems

### reg ccr

Set condition code register.

**Syntax**:

```
reg ccr <value_hex>
```

**Parameters**:

- `value_hex`: New value for condition code register (8-bit)

**Example**:

```
> reg ccr C0
OK: CCR set to $C0
```

**CCR Flags**:

- Bit 7: Always 1 (fixed)
- Bit 6: Always 0 (fixed)
- Bit 5: Half-carry (H)
- Bit 4: Interrupt mask (I)
- Bit 3: Negative (N)
- Bit 2: Zero (Z)
- Bit 1: Overflow (V)
- Bit 0: Carry (C)

### bootloader

Enter RP2350 bootloader mode for firmware updates.
This will make a USB MSC drive available named `RP2350`.
Just drop a `.uf2` file in that drive to update the firmware.

**Syntax**:

```
bootloader
```

**Example**:

```
> bootloader
Entering bootloader mode...
[Connection lost]
```

**What Happens**:

1. Emulator enters BOOTSEL mode
2. USB disconnects
3. Board appears as "RP2350" mass storage device
4. Drag `.uf2` file to update firmware

**To Exit Bootloader**:

- Power cycle the board
- Or press the board's `RESET` button
- Or flash new firmware (auto-resets)

**Warning**: This command is irreversible without a power cycle or RESET!

### boot

Enter RP2350 bootloader mode (alias for `bootloader`).

**Syntax**:

```
boot
```

**Example**:

```
> boot
Entering bootloader mode...
[Connection lost]
```

**Notes**:

- Same functionality as `bootloader` command
- Provided as a shorter alternative

### bus_read

Read byte from hardware bus.

**Syntax**:

```
bus_read <addr_hex>
```

**Parameters**:

- `addr_hex`: Address in hexadecimal

**Example**:

```
> bus_read 5000
86
```

**Notes**:

- Reads directly from hardware bus (bypasses mapped memory)
- Useful for debugging hardware interface
- E clock is automatically started if needed

### bus_write

Write byte to hardware bus.

**Syntax**:

```
bus_write <addr_hex> <data_hex>
```

**Parameters**:

- `addr_hex`: Address in hexadecimal
- `data_hex`: Data byte in hexadecimal

**Example**:

```
> bus_write 0100 42
OK
```

**Notes**:

- Writes directly to hardware bus (bypasses mapped memory)
- Useful for debugging hardware interface
- E clock is automatically started if needed

### readb

Read block from hardware bus.

**Syntax**:

```
readb <addr_hex> <len_hex>
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `len_hex`: Number of bytes to read in hexadecimal

**Example**:

```
> readb 5000 40
Reading $0040 bytes from $5000:
5000: 86 42 4E FF FF FF FF 7E 50 00 97 10 7E 50 2E 20
5010: 97 10 7E 50 2E 20 97 10 7E 50 2E 20 AA 01 26 45
5020: 3D 0E 00 01 86 FF 97 53 97 54 3D 27 58 A7 54 58
5030: 0E 00 01 86 FF 97 53 97 54 3D 27 58 A7 54 58 0E
```

**Notes**:

- Reads directly from hardware bus (bypasses mapped memory)
- Useful for debugging hardware interface
- E clock is automatically started if needed
- Maximum length: 1024 bytes per command

### writeb

Write block to hardware bus.

**Syntax**:

```
writeb <addr_hex> <data_hex...>
```

**Parameters**:

- `addr_hex`: Starting address in hexadecimal
- `data_hex...`: Data bytes in hexadecimal (space-separated)

**Example**:

```
> writeb 0100 DE AD BE EF
OK
```

**Notes**:

- Writes directly to hardware bus (bypasses mapped memory)
- Useful for debugging hardware interface
- E clock is automatically started if needed
- Can write multiple bytes in one command
- Values are truncated to 8 bits

### scan_memory

Auto-detect and configure memory map by scanning the target system's bus.

**Syntax**:

```
scan_memory
```

**Example**:

```
> scan_memory
Starting memory scan...
Scanning 256 pages...
Scan complete
Architecture: Williams System 7

Scan Results:
  $0000-$13FF: RAM
  $5000-$7FFF: ROM
  $0100-$01FF: CMOS

Memory Configuration:
  ROM: $5000-$7FFF (12288 bytes)
  RAM: $0000-$13FF (5120 bytes)
  CMOS: $0100-$01FF (256 bytes)

Copied 12 ROM pages from bus
ROM contents saved to flash
Memory scan and configuration complete
```

**What it does**:

1. **Scans all 256 pages** (256-byte blocks) of the 64KB address space
2. **Detects memory types** by testing each page:
   - **ROM**: Read-only memory with consistent data
   - **RAM**: Read/write memory that passes write tests
   - **CMOS**: Special RAM patterns (Williams high nybble=0xF, Bally low nybble=0xF)
   - **PIA**: 6820/6821 Peripheral Interface Adapter chips
   - **Empty**: All 0xFF or all 0x00
   - **Bally Zero Page**: Special RAM pattern at $0000 (stays unmapped for PIA access)
3. **Recognizes architecture** based on detected patterns:
   - Early Bally/Stern: 13-bit decoding, Bally zero page, Bally CMOS
   - Williams System 7: CMOS at specific addresses, RAM mirroring, 15-bit decoding
   - Williams System 11: Contiguous RAM at start, 16-bit decoding
4. **Analyzes address decoding** to determine how many address bits are decoded (13-16)
5. **Builds memory map** with appropriate mappings and aliases
6. **Copies ROM contents** from bus to persistent flash storage
7. **Saves configuration** to flash for use on next boot

**Example (Early Bally with 13-bit decoding)**:

```
> scan_memory
Starting memory scan...
Scanning 256 pages...
Scan complete
Architecture: Early Bally or Stern (13 bits decoded)

Memory Configuration:
  ROM: $1200-$1FFF (3584 bytes)
  RAM: $0100-$01FF (256 bytes)
  Architecture: Early Bally or Stern (decoded 13 bits)

Memory map and ROM contents have been saved to flash.
```

**Notes**:

- Automatically halts emulator during scan if running
- Requires target system to be connected and powered
- May take 10-30 seconds depending on target system
- Configuration is saved and used automatically on reboot
- Useful for initial setup or when changing target systems
- For Bally boards, the zero page ($0000-$00FF) stays unmapped for PIA access

### verify_memory

Verify current memory configuration matches hardware.

**Syntax**:

```
verify_memory
```

**Example**:

```
> verify_memory
Verifying memory configuration...
OK: Memory configuration matches hardware

> verify_memory
ERROR: RAM mismatch - run 'scan_memory' to update
```

**What it does**:

1. **Checks saved configuration** against current hardware
2. **Tests RAM regions** by writing/reading test patterns
3. **Validates ROM regions** (should not be writable)
4. **Reports discrepancies** if hardware doesn't match saved map

**Possible Results**:

- `OK: Memory configuration matches hardware` - All good
- `ERROR: RAM mismatch - run 'scan_memory' to update` - RAM not found where expected
- `WARNING: ROM/RAM differs from saved - run 'scan_memory' to update` - Minor differences detected
- `ERROR: No saved memory map - run 'scan_memory' first` - No configuration saved

**Notes**:

- Useful for diagnosing hardware changes or connection issues
- Non-destructive (restores any test data written)
- Run after changing target systems or if emulation seems unstable

### map show

Display the current memory mapping. Shows only the unique address space based on the number of decoded address bits.

**Syntax**:

```
map show
```

**Example (Williams System 7, 15 bits decoded)**:

```
> map show
Memory Map ($0000-$7FFF, 15 bits decoded):
  $0000-$00FF: RAM
  $0100-$01FF: CMOS
  $0200-$13FF: RAM
  $1400-$1FFF: UNMAPPED
  $2000-$20FF: PIA
  ...
  $5000-$7FFF: ROM
```

**Example (Early Bally, 13 bits decoded)**:

```
> map show
Memory Map ($0000-$1FFF, 13 bits decoded):
  $0000-$00FF: UNMAPPED
  $0100-$01FF: RAM
  $0200-$03FF: UNMAPPED
  $0400-$05FF: ROM
  ...
  $1200-$1FFF: ROM
```

**Notes**:

- Only displays the unique address space (not aliased regions)
- For 16-bit decoding: shows full $0000-$FFFF
- For 15-bit decoding: shows $0000-$7FFF (32KB unique)
- For 13-bit decoding: shows $0000-$1FFF (8KB unique)
- UNMAPPED regions route to the physical bus (for PIAs, external peripherals)
- RAM and ROM are handled internally by the emulator for fast access

## Asynchronous Messages

The emulator reports these on its own, between command responses:

| Message | Meaning |
|---------|---------|
| `CPU halted at breakpoint at PC=$xxxx Prior PC=$yyyy` | Breakpoint hit (followed by a register line) |
| `CPU halted at PC=$xxxx` | Stopped by `halt` |
| `*** UNIMPLEMENTED OPCODE: $oo at PC=$xxxx *** CPU halted` | Illegal instruction |
| `HCF ($DD) at PC=$xxxx: CPU halted` | `HCF` executed |
| `  PC=$xxxx (...) A=... B=... X=... SP=... CCR=...` | A `step` sequence finished |
| `CPU stopped at PC=$xxxx` | `next` or `until` reached its address (followed by a register line) |
| `HIT: PC=$xxxx hits=n Prior PC=$yyyy` | A `trig ... notify` address was reached (emulator keeps running) |
| `CPU reset: PC=$xxxx` | Reset (command, `/RESET` pin, or after loading) |
| `(n emulator events dropped)` | The event queue overflowed |

## Command Line Editing

### Supported Keys

| Key | Action |
|-----|--------|
| Backspace | Delete previous character |
| Delete | Delete character at cursor |
| Enter | Execute command |
| Ctrl+C | Clear current line |

### Command History

Not currently implemented. Each command must be typed fresh.

## Script Examples

### Initial Setup Script

```bash
# Configure memory (not necessary if these defaults are OK)
config rom 5000 3000
config ram 0000 1400

# Load ROM
load
[paste HEX file]

# Reset and run
reset
run
```

### Debug Script

```bash
# Halt CPU
halt

# Check status
status

# Inspect memory
read 0000 100    # RAM
read 5000 100    # ROM
read 01FE 2      # Stack

# Check CMOS (first 256 bytes)
read 0100 100

# Resume
run
```

### CMOS Test Script

```bash
# Write test pattern
write 0100 DE AD BE EF

# Verify write
read 0100 4

# Simulate power cycle (reset)
reset

# Verify persistence
read 0100 4
```

### ROM Reload Script

```bash
# Halt if running
halt

# Load new ROM
load
[paste HEX file]

# Reset to new code
reset

# Start execution
run
```

## Error Messages

### Common Errors

| Error | Cause | Solution |
|-------|-------|----------|
| `ERROR: Unknown command` | Invalid command | Type `help` for list |
| `ERROR: Failed to load EPROM` | Bad HEX format | Check HEX file |
| `ERROR: Usage: ...` | Wrong parameters | Check command syntax |
| `ERROR: Failed to save CMOS` | Flash error | Retry or check hardware |
| `HEX address $XXXX outside ROM/CMOS range` | Address out of bounds | Check memory config |

### Debug Strategies

1. **Command Not Working**:

   ```
   > help           # Verify command syntax
   > config         # Check current configuration
   > status         # Check CPU state
   ```

2. **Memory Access Issues**:

   ```
   > config         # Verify memory map
   > read [addr] 1  # Test single byte read
   > write [addr] 42
   > read [addr] 1  # Verify write
   ```

3. **Program Not Running**:

   ```
   > halt           # Stop execution
   > read 7FF8 8    # Check vectors
   > status         # Check PC value
   > reset          # Reload from vectors
   > run
   ```

## Tips and Tricks

### Memory Dump to File

**macOS/Linux**:

```bash
screen -L /dev/tty.usbmodem14201
[Type commands]
[Exit: Ctrl+A, K]
# Output saved to screenlog.0
```

### Automated Testing

```bash
# Create test.txt with commands:
load
:10500000864200...
:00000001FF
reset
run
halt
status

# Send via serial:
cat test.txt > /dev/tty.usbmodem14201
```

### CMOS Backup

```bash
# Use read command to dump CMOS to console
> read 0100 100

# To backup CMOS data, copy the output manually
# and recreate as Intel HEX format if needed for restoration
```

### Quick Memory Check

```bash
# Write known pattern
write 0100 AA 55 AA 55

# Read back
read 0100 4

# Should match: AA 55 AA 55
```

## See Also

- [Getting Started](Getting-Started.md) - Quick start guide
- [Memory Map](Memory-Map.md) - Memory layout
- [Architecture](Architecture.md) - System design
- [Hardware Connection](Hardware-Connection.md) - Physical setup
