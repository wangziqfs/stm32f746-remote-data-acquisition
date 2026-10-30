# Remove UART CRC Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Remove CRC16 completely from the USART6 data frame without adding a replacement checksum.

**Architecture:** The existing header, metadata, payload-length field, and processed payload remain unchanged. The frame ends immediately after its payload, so the maximum frame buffer shrinks from 262 to 260 bytes.

**Tech Stack:** STM32F746 HAL C and PowerShell structural verification.

## Global Constraints

- Delete the CRC16 function, polynomial, local CRC variable, calculation, and two appended bytes.
- Do not add XOR, checksum, or another integrity field.
- Keep frame bytes 0-9 and payload construction unchanged.
- Set `UART_TX_BUFFER_SIZE` to 260.
- Keep all USART6, DMA, command, sampling, and scheduling behavior unchanged.
- Do not use Git and do not compile.

---

### Task 1: Change the verification contract

**Files:**
- Modify: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Produces: a test that requires a 260-byte frame buffer and rejects all CRC implementation symbols.

- [x] **Step 1: Update the assertions**

Replace the 262-byte assertion with:

```powershell
Require-Match $uartHeader '#define\s+UART_TX_BUFFER_SIZE\s+260' 'UART TX buffer size is not 260'
```

Remove the polynomial requirement and add:

```powershell
Reject-Match ($uartHeader + $uartSource) 'CRC|crc|0x1021|0xFFFF' 'UART protocol still contains CRC implementation'
```

- [x] **Step 2: Verify the test fails before production changes**

Run `powershell -ExecutionPolicy Bypass -File tests\verify_uart_communication.ps1`.

Expected: failure because the buffer is still 262 bytes and CRC code still exists.

### Task 2: Remove CRC from the UART frame

**Files:**
- Modify: `Core/Inc/Send_uart.h`
- Modify: `Core/Src/Send_uart.c`

**Interfaces:**
- Preserves: `void Send_uart_frame_build(void)` and `UART_tx_length`.
- Changes: frame length ends at the payload instead of after a CRC field.

- [x] **Step 1: Shrink the frame buffer**

Set:

```c
#define UART_TX_BUFFER_SIZE         260
```

- [x] **Step 2: Delete all CRC implementation**

Delete `Send_uart_crc16()`, the local `crc` variable in `Send_uart_frame_build()`, the CRC calculation, and the call that appends CRC. End the builder with:

```c
UART_tx_length = index;
```

At all channels enabled, `index` is exactly `10 + 100 + 100 + 50 = 260`.

### Task 3: Synchronize documentation and verify

**Files:**
- Modify: `docs/superpowers/plans/2026-09-25-usart6-data-command-implementation.md`
- Test: `tests/verify_uart_communication.ps1`
- Test: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_digital_sampling.ps1`

- [x] **Step 1: Remove stale CRC instructions from the original implementation plan**

Change the frame size to 260 and state that the frame ends immediately after the payload. Remove CRC-specific construction and verification instructions.

- [x] **Step 2: Run all static tests**

Run all three PowerShell verification scripts. Expected: all exit 0.

- [x] **Step 3: Run a final source scan**

Require no case-insensitive match for `crc`, `0x1021`, `0xFFFF`, or the old size `262` in `Core/Inc/Send_uart.h` and `Core/Src/Send_uart.c`. The test and documentation may mention that CRC was removed, but they must not instruct the implementation to calculate or append one. Do not compile.
