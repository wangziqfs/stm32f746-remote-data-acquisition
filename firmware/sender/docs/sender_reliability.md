# Sender coherent acquisition and UART recovery

All work is in the isolated sender copy. No ST-Link, board, IDE process, or live project was accessed. There are no new production C files or build-list additions; existing `function.c`, `send_uart.c`, headers, and the startup hook in `main.c` contain the implementation.

Exact edited/added files relative to this isolated sender root:

```text
Core/Inc/function.h
Core/Inc/send_uart.h
Core/Src/function.c
Core/Src/send_uart.c
Core/Src/main.c
tools/run_host_tests.py
tests/host/stm32f7xx_hal.h
tests/host/sender_tests.c
tests/host/red-baseline.txt
tests/host/green-results.txt
tests/host/legacy-structure-results.txt
tests/verify_digital_sampling.ps1
tests/verify_microphone_sampling.ps1
tests/verify_uart_communication.ps1
tests/verify_digital_sampling.ps1.legacy.txt
tests/verify_microphone_sampling.ps1.legacy.txt
tests/verify_uart_communication.ps1.legacy.txt
docs/sender_reliability.md
```

`tests/host/sender_tests.exe` is a generated host executable, rebuilt by the runner; it is not an MCU source or firmware artifact.

## Lifecycle and ownership

1. After HAL peripheral initialization, main calls `Acquisition_start()` instead of independently starting ADC DMA and TIM2. It starts at 10ms/50 points. `Send_uart_start()` arms UART RX; default channels remain OFF and PWM stays 1000Hz.
2. TIM2 TRGO launches each two-rank ADC conversion; its interrupt samples and packs the three GPIOs at that same sample position. DMA NDTR must correspond to before/during/after the expected ADC pair. A missed timer update invalidates acquisition and schedules a coordinated restart.
3. ADC half/full callbacks require the expected half, matching digital block generation, and DMA ownership of the opposite half. They copy 200 ADC bytes and 50 packed digital bytes into one staging block using two contiguous `memcpy` calls. NDTR ownership is checked before and after the copy. Scan code and a monotonic internal capture generation travel with the block.
4. `Acquisition_process()` snapshots the approximately 256-byte staging struct while IRQs are masked; conversion to mV and CH1/CH2/digital array updates happen in main with IRQs enabled. Existing `CH1_process()` invokes it; CH2/digital processing names remain compatible no-op wrappers. Legacy `*_dataprocess(start_index)` wrappers process the coherent staging block and do not read live DMA memory.
5. F/G/H run in main, stop TIM2 and ADC DMA, discard partial/old publication, reset both sample positions, and restart at the requested period. Data-bearing packets wait for a complete fresh block and use that block's scan tag. A mask-zero status remains exactly eight bytes and can report the requested scan setting before waveform capture is ready.
6. `Tx_command_process()` remains a direct **main-context** API for tests/local callers. UART RxCplt only queues valid A-I bytes (31 usable slots; overflow drops newest and increments `uart_command_drops`). `Send_uart_process()` services recovery, drains the captured queue head once, processes acquisition, and sends a due 40ms snapshot. It must be called regularly from main even if transmission is idle. Channel configuration is captured as one mask per frame. RX interrupts cannot mutate it during packing.
7. Active TX bytes remain immutable until completion or successful abort. Failed/busy starts schedule main-context abort and DMA ownership repair; they do not immediately resend. UART errors cause main-context abort/rearm without enqueuing the last received byte. A 100ms timeout recovers a missing TX completion. ADC start failure, lost alignment, and ADC DMA errors restart acquisition in main. HAL abort/re-init retries keep buffers unavailable while hardware is unable to stop. `Sender_dma_prepare()` is a shared main-only helper, called after peripheral DMA requests/triggers have stopped; it also handles HAL DMA BUSY/TIMEOUT states which UART abort can otherwise skip.

`UART_scan_time_code` is the requested command setting; waveform headers use `Acquisition_scan_code()`. `Acquisition_frame_ready()` tells main whether coherent waveform arrays are available. `acquisition_generation` identifies the converted complete capture; counters naturally wrap at uint32 boundaries. `acquisition_dropped_blocks` counts invalid acquisition boundaries/alignment, not intentional intermediate blocks skipped by the 25Hz sender. `uart_transport_errors` and `uart_command_drops` are diagnostics only and add no wire fields.

## Verification

Run `python tools/run_host_tests.py` with the supplied GCC8 path, or set `CC` to another compatible host GCC. It compiles the real two production C files with `-Wall -Wextra -Werror -O2`; only HAL/hardware operations are stubbed. Each named case runs in a fresh process.

- Original baseline: **2/12 passed**, ten intended behavior failures (ISR commands, stale scan, mixed/overwritten data, ownership, RX/TX errors, busy TX, timeout, RX rearm, overflow). Recorded in `tests/host/red-baseline.txt`.
- Expanded tests exposed and fixed four additional failures: errored RxCplt byte delivery before HAL ErrorCallback, DMA BUSY when UART DMAT was never enabled, ISR rearm failure interrupting main rearm, and capture generation reuse across scan restart (13/17 before fixes).
- Default status-before-capture case was observed RED (0/1) and then GREEN after allowing safe mask-zero status.
- Final suite: **26/26 passed**, including all 96 scan/mask frames, exact AA55/header8/50 points/little-endian mV/dynamic payload, second-half/newest-block coherence, DMA crossing during snapshot, delayed DMA callbacks, missing digital boundary, missed TIM2 event, ADC start/error recovery, in-flight TX immutability, failed abort/re-init, six-frequency PWM cycle, queue overflow, and transport recovery without command replay.
- Host GCC syntax-only compilation against the project's **actual HAL/CMSIS headers**, including changed `main.c`, passed with `-Werror` (host pointer-width cast warnings disabled for the 64-bit host).
- `verify_debug_lcd.ps1` still passes. The other three historical PS scripts contained source-shape assertions that were already stale or explicitly forbade required error recovery. Their original bytes are preserved as `tests/verify_*.ps1.legacy.txt`; the executable scripts now invoke this full behavior suite and propagate its exit status. The old failure output is retained in `tests/host/legacy-structure-results.txt` for audit.
- Final observed exit codes: `verify_debug_lcd.ps1` **0**; `verify_digital_sampling.ps1` **0 (26/26)**; `verify_microphone_sampling.ps1` **0 (26/26)**; `verify_uart_communication.ps1` **0 (26/26)**. A separate direct runner invocation also returned **0 (26/26)** and is saved as `tests/host/green-results.txt`.

## Remaining hardware verification

The fastest sample period is 20us and a DMA half spans 1ms. Both boundary IRQ copies total 250 bytes; main's masked copy is approximately 256 bytes. There is no division, conversion, or per-point loop in the boundary IRQ. Runtime is expected to be a few microseconds at 216MHz, but this is an estimate, not a board measurement. Parent must measure the Debug-build interrupt/masked-copy duration and actual GPIO/ADC edge skew; check that normal operation does not raise the alignment/drop counter. IRQ ordering relies on the existing TIM2 and ADC DMA priority 0, with TIM2's lower IRQ number serviced first when both are pending. Physical GPIO sampling is software timed and has IRQ latency/sequential pin-read skew.

The current project does not enable D-cache. Enabling cache later requires DMA cache maintenance or noncacheable buffer placement. Host tests do not establish pin routing, analog accuracy, actual PWM edges, 5kHz pulse width, or physical capture synchronization. Parent performs the full ARM build in the actual CubeIDE project after safe synchronization, fresh review, and all board access. Legacy A-E/I events still have no ACK/deduplication protocol: overflow or transport errors can drop an event; recovery intentionally never guesses or repeats it.

## Root integration and hardware timing follow-up

Fresh review exposed two missing cases. Display touch holds now survive a failed I2C poll without repeating I. Sender missed-boundary and full-buffer-epoch regressions were observed RED, then fixed using independent Cortex-M7 DWT timing and stricter DMA-position acceptance. The full sender suite is now28/28; the cross-project test still covers all96 frames and A-I feedback.

Actual O0 Flash-fetch/copy timing initially exceeded the20us period and stopped fresh1ms publication. Sender main now enables instruction cache only, and Acquisition_process/digital_process/complete_block use GCC O2 even when the rest of Debug remains O0. D-cache stays disabled. Actual acceptance and final timing measurements are recorded separately, not inferred from host tests.

DWT counters acquisition_irq_max_cycles, acquisition_copy_max_cycles and acquisition_digital_max_cycles expose measured maximum hot-path durations. TIM2 freezes while the CPU is halted by a debugger; paused acquisition is not continuous physical evidence.

## Final hardware correction and verification (2026-10-25)

The first DWT version anchored each deadline to the previous ISR arrival, which could hide a missed event following a late IRQ. It now advances the independently scheduled absolute sample deadline by exactly one period. Current ADC conversion may be before, within, or after its pair; NDTR alone cannot distinguish that from a missed event. Absolute epoch checks plus half ownership/generation checks do distinguish it. The late_current and late_then_missed regressions cover both cases.

Aligned word copies avoid slow nano-libc memcpy in the 20us path; the digital trailing two bytes are copied explicitly. varying_samples verifies all fifty varying values, both DMA halves and both trailing bytes through the real serializer. Final suite: 31/31 sender cases, plus the actual sender/display cross-project matrix of 96 frames.

On physical boards with a D10-to-D7 wire, the 1ms/50-point scan advanced 3030 acquisition generations over 3003ms with no added acquisition drops or sender UART errors. Measured maxima at 216MHz: boundary IRQ1137 cycles=5.264us; masked main copy574=2.657us; digital IRQ435=2.014us. These are observed maxima in this run, not guaranteed worst-case bounds.

Physical D1 captured all six PWM settings; 5kHz/50% produced five consecutive high samples at20us each, demonstrating100us high pulses. 10kHz resolves a five-sample period with high/low alternating2/3 samples. ADC and D2/D3 simultaneous physical verification is recorded separately after wiring; this D1 test does not establish those other pins.
