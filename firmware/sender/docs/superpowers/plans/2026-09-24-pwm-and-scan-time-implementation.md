# PWM Output and CH1 Scan Time Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add PA8/TIM1_CH1 square-wave output and runtime selection of the 10 ms, 5 ms, and 1 ms CH1 scan-time settings.

**Architecture:** CubeMX-generated initialization remains in `main.c` and `.ioc`. Runtime control functions live in the existing `function` module and operate on the global TIM1/TIM2 HAL handles. TIM2 keeps a 1 MHz counter and changes ARR by scan-time selection; TIM1 keeps a 1 MHz counter and changes ARR/CCR1 by requested PWM frequency.

**Tech Stack:** STM32F746 HAL, STM32CubeIDE/CubeMX project metadata, PowerShell structural verification, ARM GCC when available.

## Global Constraints

- PWM output is PA8/TIM1_CH1 (Arduino D10), 100 Hz through 10 kHz, approximately 50 percent duty cycle.
- PWM defaults to 1 kHz.
- CH1 scan-time values are exactly 10000, 5000, or 1000 microseconds per division, with 50 samples per division.
- TIM2 remains the ADC3 TRGO source with PSC=107.
- ADC3 DMA remains running while TIM2 scan timing changes.
- Do not add an ADC error callback or UART framing.
- This is a local non-Git project; omit commit steps.

---

### Task 1: Add a failing structural feature check

**Files:**
- Create: `tests/verify_pwm_scan.ps1`
- Test: `tests/verify_pwm_scan.ps1`

**Interfaces:**
- Consumes: current CubeIDE project files.
- Produces: a repeatable check for TIM1 initialization, PA8 configuration, public control interfaces, frequency limits, and scan-time mappings.

- [x] **Step 1: Write the structural test**

The script reads `main.c`, `function.h`, `function.c`, and `Data_send.ioc`; it fails unless all required symbols and exact scan mappings are present. It also verifies the arithmetic boundary values: TIM2 ARR 199/99/19 and TIM1 counts 10000/1000/100 for 100/1000/10000 Hz.

- [x] **Step 2: Run test to verify it fails**

Run: `powershell -ExecutionPolicy Bypass -File tests/verify_pwm_scan.ps1`

Expected: nonzero exit with missing TIM1/PWM/scan-time requirements.

---

### Task 2: Add generated-style TIM1 PWM configuration

**Files:**
- Modify: `Data_send.ioc`
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/stm32f7xx_hal_msp.c`

**Interfaces:**
- Consumes: STM32 HAL TIM APIs and PA8.
- Produces: global `TIM_HandleTypeDef htim1`, `MX_TIM1_Init()`, and PA8 alternate-function setup for TIM1_CH1.

- [x] **Step 1: Update CubeMX metadata**

Add TIM1 PWM Channel 1, PA8/TIM1_CH1, PSC=215, ARR=999, Pulse=500, PWM Mode 1, active-high polarity, and ARR preload.

- [x] **Step 2: Add TIM1 initialization and MSP setup**

Add the generated-style `MX_TIM1_Init()` call and definition, TIM1 clock enable/disable handling, and PA8 AF1 push-pull initialization through the TIM post-init function.

- [x] **Step 3: Re-run structural test**

Expected: PWM control-interface checks still fail, while TIM1/PA8 initialization checks pass.

---

### Task 3: Implement scan-time and PWM runtime controls

**Files:**
- Modify: `Core/Inc/function.h`
- Modify: `Core/Src/function.c`
- Modify: `Core/Src/main.c`

**Interfaces:**
- Produces: `void set_scan_time(uint32_t scan_time)`.
- Produces: `void CH2_process(uint32_t frequency)`.
- Produces: `void PWM_set_frequency(uint32_t frequency)`.
- Produces: `void PWM_stop(void)`.

- [x] **Step 1: Declare public constants and APIs**

Expose scan-time constants for 10000, 5000, and 1000 microseconds, PWM min/max/default frequencies, and the four function prototypes.

- [x] **Step 2: Implement scan-time validation and update**

Accept only the three public scan-time constants. Compute `sample_period = scan_time / 50`, stop TIM2, set PSC to107 and ARR to `sample_period - 1`, generate an update, clear the counter, and restart TIM2. Return `HAL_ERROR` without changing hardware for any other value.

- [x] **Step 3: Implement PWM frequency validation and update**

Accept only 100 through 10000 Hz. Compute the rounded period count as `(1000000 + frequency / 2) / frequency`, set ARR to count minus one, set CCR1 to half the count, and generate an update. The void start and stop functions delegate to HAL PWM APIs without propagating HAL status.

- [x] **Step 4: Start default PWM from main**

After ADC DMA and TIM2 startup, call `CH2_process(PWM_DEFAULT_FREQUENCY)`.

- [x] **Step 5: Run structural test to verify it passes**

Run: `powershell -ExecutionPolicy Bypass -File tests/verify_pwm_scan.ps1`

Expected: PASS with all requirements and arithmetic checks satisfied.

---

### Task 4: Build and inspect the complete project

**Files:**
- Verify: all modified source and project files.

**Interfaces:**
- Consumes: completed Tasks 1 through 3.
- Produces: build evidence or a precise report that the CubeIDE command-line toolchain is unavailable.

- [x] **Step 1: Locate the configured ARM GCC/CubeIDE build command**

Inspect `.cproject`, local build directories, and PATH without changing the project.

- [ ] **Step 2: Build the project (skipped at user request)**

Use the existing CubeIDE headless builder or generated makefile when available. Require exit code zero before reporting compilation success.

- [x] **Step 3: Run final requirement checks**

Re-run `tests/verify_pwm_scan.ps1`, inspect exact diffs/content, and confirm no `HAL_ADC_ErrorCallback` was introduced.
