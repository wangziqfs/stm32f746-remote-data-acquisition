# USART6 Data Transmission and Command Design

## Scope

Add direct 3.3 V TTL communication between the acquisition STM32F746 and a second MCU. The acquisition MCU sends only processed 50-point waveform data and receives single-byte control commands. UART application code is isolated in `Core/Inc/Send_uart.h` and `Core/Src/Send_uart.c`.

This design implements the basic scan-time choices already supported by the project: 10 ms, 5 ms, and 1 ms. The 500 us and 100 us enhanced time bases remain outside this implementation.

## Physical Connection and USART Configuration

- Peripheral: USART6 asynchronous full duplex.
- TX pin: PC6, alternate function USART6_TX.
- RX pin: PC7, alternate function USART6_RX.
- Wiring: acquisition PC6/TX to receiver RX, acquisition PC7/RX to receiver TX, and common ground.
- Electrical level: 3.3 V TTL only; neither side may output 5 V to an STM32 input.
- Format: 115200 bit/s, 8 data bits, no parity, 1 stop bit, no hardware flow control, oversampling by 16.
- Receive method: one-byte interrupt reception through USART6 IRQ.
- Transmit method: DMA, using a Cube-selected USART6_TX DMA2 stream that does not conflict with ADC3 DMA2 Stream0. DMA2 Stream6/Channel 5 is preferred when CubeMX accepts it.
- USART6 and transmit-DMA interrupts are enabled.

Direct TTL is accepted for this implementation. It is intended for short bench wiring and is not considered a robust implementation of the task sheet's 5 m communication-distance enhancement.

## File Responsibilities

### `Core/Inc/Send_uart.h`

Defines the public UART application interface, frame constants, command constants, channel state variables, communication counters, and externally visible processed send buffers.

Public functions return `void`:

```c
void Send_uart_start(void);
void Send_uart_process(void);
void Send_uart_command_process(uint8_t command);
void Send_uart_frame_build(void);
```

### `Core/Src/Send_uart.c`

Owns USART6 command reception, command counters, channel enable states, 40 ms send scheduling, frame construction, transmit-DMA start, transmit-busy state, dropped-frame count, and UART callbacks.

### Existing files

- `main.c` configures USART6/DMA through Cube-generated initialization, calls `Send_uart_start()` once after peripheral initialization, and calls `Send_uart_process()` from the main loop.
- `function.c` continues sampling and creates the processed CH1-CH5 waveform data. It does not transmit UART data.
- ADC and TIM2 interrupt callbacks do not perform UART transmission.

## Command Protocol

Commands are single uppercase ASCII bytes. No terminator is required.

| Command | Action |
|---|---|
| `A` | Toggle CH1 transmission |
| `B` | Toggle CH2 transmission |
| `C` | Toggle CH3 transmission |
| `D` | Toggle CH4 transmission |
| `E` | Toggle CH5 transmission |
| `F` | Select 10 ms scan time |
| `G` | Select 5 ms scan time |
| `H` | Select 1 ms scan time |

Channel commands use:

```c
uint32_t channel_command_count[5];
uint8_t channel_enable[5];
```

For commands `A` through `E`, the command index is `command - 'A'`. The corresponding counter is incremented and `channel_enable[index]` is assigned `channel_command_count[index] % 2`. Counts and enables start at zero, so the first command enables a channel and the second disables it.

Commands `F`, `G`, and `H` directly call `set_scan_time(SCAN_TIME_10MS)`, `set_scan_time(SCAN_TIME_5MS)`, and `set_scan_time(SCAN_TIME_1MS)`. They do not toggle and do not use the channel counters. Unknown bytes increment `UART_invalid_command_count` without changing acquisition state.

The USART receive-complete callback processes one command and immediately rearms `HAL_UART_Receive_IT()` for one byte. It does not construct or transmit frames.

## Processed Waveform Data

UART never transmits the raw interleaved `ADC_buffer`.

- CH1 produces 50 unsigned 16-bit values converted to millivolts.
- CH2 produces 50 unsigned 16-bit values converted to millivolts.
- CH3-CH5 produce 50 synchronized digital samples packed into one byte per sample: bit 0 is CH3, bit 1 is CH4, and bit 2 is CH5.
- Disabled channels continue to be sampled. Channel enable state controls only inclusion in UART frames, preserving ADC scan order and synchronization.

Main-loop processing updates the latest processed waveform buffers. `Send_uart_process()` copies the selected latest data into its independent transmit buffer before starting DMA. The UART DMA never reads directly from a buffer being updated by ADC DMA or channel processing.

## Data Frame

All multibyte integers use little-endian byte order.

| Field | Size | Meaning |
|---|---:|---|
| Header | 2 | `0xAA 0x55` |
| Version/type | 1 | `0x01`, processed waveform data |
| Sequence | 2 | Incrementing data-frame number |
| Channel mask | 1 | Bits 0-4 represent CH1-CH5 |
| Scan-time code | 1 | 0=10 ms, 1=5 ms, 2=1 ms |
| Sample count | 1 | 50 |
| Payload length | 2 | Payload byte count |
| Payload | variable | Enabled processed channels |

Payload order is fixed by channel number:

1. If CH1 is enabled, append 50 16-bit millivolt samples.
2. If CH2 is enabled, append 50 16-bit millivolt samples.
3. If any of CH3-CH5 is enabled, append 50 packed digital bytes. Disabled digital-channel bits are forced to zero.

The receiver uses the channel mask and payload length to parse optional channel blocks. The next transmitted frame's channel mask confirms the current enable state; a separate acknowledgement packet is not required for the basic implementation.

## Send Scheduling and Throughput

`Send_uart_process()` schedules one frame every 40 ms, producing 25 frames per second. This exceeds the task requirement of 20 frames per second without coupling UART transmission to every ADC half/full callback.

With all channels enabled, the payload is 250 bytes: 100 bytes for CH1, 100 bytes for CH2, and 50 packed digital bytes. The complete frame is 260 bytes, or about 6500 bytes/s at 25 frames/s. An 8N1 115200-bit/s UART provides approximately 11520 payload bytes/s, leaving margin for processing and timing jitter.

If a previous transmit DMA operation is still active at the next 40 ms deadline, the new frame is skipped and `UART_drop_count` is incremented. Sampling and the main loop must never block waiting for UART transmission.

## Error Handling

- `HAL_UART_TxCpltCallback()` clears the transmit-busy state for USART6.
- A USART6 receive error increments `UART_error_count`, flushes or clears the receive state as required by HAL, and rearms one-byte interrupt reception.
- An unknown command increments `UART_invalid_command_count`.
- The receiving MCU rejects frames with an invalid header, payload length, sample count, or channel mask. The protocol does not contain a checksum or CRC field.
- No `printf()` and no blocking `HAL_UART_Transmit()` are used in the periodic data path.

## Verification

Static checks must confirm:

- USART6 uses PC6/PC7 at 115200 8N1.
- USART6 receive IRQ and TX DMA are enabled without colliding with ADC3 DMA2 Stream0.
- `Send_uart.h` and `Send_uart.c` own the UART application logic.
- Commands A-E toggle exactly one channel using counter parity.
- Commands F-H select 10 ms, 5 ms, and 1 ms respectively.
- Frames contain only processed waveform buffers and never reference `ADC_buffer`.
- TX DMA uses an independent frame buffer and skips rather than blocks when busy.
- Data frame construction matches the documented field order and ends immediately after the payload.
- No UART transmission occurs inside ADC or TIM2 callbacks.

Runtime verification, when later authorized, should use a second MCU or a serial decoder to test all eight commands, channel masks, scan-time codes, frame-length handling, continuous 25-frame/s transmission, and dropped-frame behavior.
