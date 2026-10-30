# Microphone ADC Sampling Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add synchronized analog microphone acquisition on PF10/ADC3_IN8 while retaining PA0/ADC3_IN0 potentiometer acquisition, TIM2 triggering, circular DMA, digital sampling, and TIM1 PWM.

**Architecture:** ADC3 uses a two-rank regular sequence. Each TIM2 update converts CH1 then CH2, and DMA stores 100 samples per channel as 200 interleaved halfwords. Main-loop channel processors independently consume matching DMA half-blocks; PWM uses its own `PWM_process()` entry point.

**Tech Stack:** STM32F746 HAL, STM32CubeIDE generated C, PowerShell structural verification.

## Global Constraints

- CH1 is PA0/ADC3_IN0 at regular rank 1.
- CH2 microphone AO is PF10/ADC3_IN8 at regular rank 2.
- ADC3 remains non-continuous, TIM2 TRGO rising-edge triggered, and circular DMA driven.
- TIM2 interrupt remains enabled for synchronized CH3-CH5 GPIO sampling.
- Public application functions return `void`; numeric constants do not use a `U` suffix.
- Keep shared DMA/interrupt data `volatile`.
- Do not add an ADC error callback.
- Do not compile the project in this task.
- Do not use Git commands or create commits.

---

### Task 1: Add the microphone acquisition structural test

**Files:**
- Create: `tests/verify_microphone_sampling.ps1`

**Interfaces:**
- Consumes: project source files and `Data_send.ioc`.
- Produces: a static test requiring ADC3 rank 1/rank 2, PF10 analog setup, interleaved DMA sizing/indexing, CH2 processing, and `PWM_process()` naming.

- [x] **Step 1: Write the failing test**

Create a PowerShell test that checks `ADC_SCAN_ENABLE`, `NbrOfConversion = 2`, `ADC_CHANNEL_8` rank 2, PF10 analog initialization, `ADC_BUFFER_SIZE`, interleaved indexing using `ADC_CHANNEL_COUNT`, both main-loop channel processors, and absence of `HAL_ADC_ErrorCallback`.

- [x] **Step 2: Run test to verify it fails**

Run: `powershell -ExecutionPolicy Bypass -File tests/verify_microphone_sampling.ps1`

Expected: exit code 1 with missing microphone acquisition requirements.

### Task 2: Configure Cube and generated HAL code for ADC3 rank 2

**Files:**
- Modify: `Data_send.ioc`
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/stm32f7xx_hal_msp.c`

**Interfaces:**
- Consumes: PF10/ADC3_IN8 and existing TIM2 TRGO.
- Produces: two-conversion ADC3 sequence and circular DMA into `ADC_buffer[ADC_BUFFER_SIZE]`.

- [x] **Step 1: Set ADC3 scan sequence**

Configure `ADC_SCAN_ENABLE`, two conversions, `ADC_CHANNEL_0` rank 1, and `ADC_CHANNEL_8` rank 2, both at 56 cycles.

- [x] **Step 2: Configure PF10 analog GPIO**

Enable GPIOF and initialize/deinitialize PF10 as analog/no-pull in the ADC3 MSP routines. Mirror the pin and sequence in `Data_send.ioc` so later Cube regeneration preserves them.

- [x] **Step 3: Start the enlarged DMA buffer**

Start ADC3 DMA with `ADC_buffer` and `ADC_BUFFER_SIZE`, keep TIM2 interrupt startup, and rename PWM startup to `PWM_process(PWM_DEFAULT_FREQUENCY)`.

### Task 3: Add interleaved CH1/CH2 processing

**Files:**
- Modify: `Core/Inc/function.h`
- Modify: `Core/Src/function.c`
- Modify: `tests/verify_digital_sampling.ps1`

**Interfaces:**
- Produces: `void CH1_process(void)`, `void CH1_dataprocess(uint32_t start_index)`, `void CH2_process(void)`, `void CH2_dataprocess(uint32_t start_index)`, and `void PWM_process(uint32_t frequency)`.

- [x] **Step 1: Define common buffer geometry**

Use 2 ADC channels, 50 points per half-block, 100 points per channel, and 200 DMA halfwords. Keep CH3-CH5 buffers at 100 entries.

- [x] **Step 2: Extract channel samples by interleaved index**

CH1 reads `ADC_buffer[(sample_index * ADC_CHANNEL_COUNT)]`; CH2 reads `ADC_buffer[(sample_index * ADC_CHANNEL_COUNT) + 1]`. Each channel publishes latest, average, millivolts, ready flags, and overrun count.

- [x] **Step 3: Update DMA callbacks and main-loop processing**

Set both channels' half/full-ready flags in the ADC callbacks. Call both channel processors in the main loop. Retain no ADC error callback.

- [x] **Step 4: Keep generic scan timing and digital buffers consistent**

Calculate the sample period from `CHANNEL_POINTS_PER_BLOCK`, wrap the digital index at `CHANNEL_BUFFER_SIZE`, and update the earlier digital structural test to those shared names.

### Task 4: Run static verification

**Files:**
- Test: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_digital_sampling.ps1`

- [x] **Step 1: Run both structural tests**

Run both PowerShell scripts and require exit code 0.

- [x] **Step 2: Inspect all touched code**

Search for stale `CH1_adc_buffer`, stale PWM-shaped `CH2_process(uint32_t ...)`, missing PF10 configuration, or any ADC error callback. Do not build or compile.
