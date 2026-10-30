# Digital Channel Sampling Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Sample PI3, PI2, and PG7 on every TIM2 update and store three digital waveforms on the same 100-sample timeline as the ADC3 DMA buffer.

**Architecture:** TIM2 remains the ADC3 TRGO source and additionally runs with update interrupts enabled. The HAL period-elapsed callback delegates GPIO reads to `digital_process()`, which writes CH3, CH4, and CH5 buffers using one shared circular index.

**Tech Stack:** STM32F746 HAL GPIO/TIM APIs, STM32CubeMX `.ioc` metadata, PowerShell structural verification.

## Global Constraints

- CH3 is PI3, CH4 is PI2, and CH5 is PG7.
- Each digital buffer contains `CH1_ADC_BUFFER_SIZE` samples with values 0 or 1.
- TIM2 continues using PSC=107 and TRGO Update for ADC3.
- Scan-time changes must preserve TIM2 update interrupts.
- Do not use input capture, EXTI, TIM1, or USART resources for digital acquisition.
- Keep the user's `void` API and numeric-literal style without `U` suffixes.
- Do not add an ADC error callback.
- Do not run a compiler unless the user later requests it.

---

### Task 1: Add and run a failing digital-acquisition structure check

**Files:**
- Create: `tests/verify_digital_sampling.ps1`

**Interfaces:**
- Consumes: `Data_send.ioc`, `main.c`, `function.h`, and `function.c`.
- Produces: a repeatable check for GPIO mappings, digital buffers, TIM2 interrupt startup, and the period-elapsed callback.

- [x] **Step 1:** Write checks for PI3/PI2/PG7 GPIO input metadata, CH3/CH4/CH5 buffers, `digital_process()`, `HAL_TIM_PeriodElapsedCallback()`, and `HAL_TIM_Base_Start_IT()`.
- [x] **Step 2:** Run the script and verify it fails because the digital acquisition feature is absent.

---

### Task 2: Configure the three digital GPIO inputs

**Files:**
- Modify: `Data_send.ioc`
- Modify: `Core/Inc/main.h`
- Modify: `Core/Src/main.c`

**Interfaces:**
- Produces: `CH3_Pin/CH3_GPIO_Port`, `CH4_Pin/CH4_GPIO_Port`, and `CH5_Pin/CH5_GPIO_Port` definitions.

- [x] **Step 1:** Add PI3, PI2, and PG7 as locked GPIO input pins with no pull in CubeMX metadata.
- [x] **Step 2:** Add generated-style pin aliases to `main.h`.
- [x] **Step 3:** Enable GPIOI/G clocks and initialize all three pins as `GPIO_MODE_INPUT`, `GPIO_NOPULL` in `MX_GPIO_Init()`.

---

### Task 3: Implement synchronized digital buffering

**Files:**
- Modify: `Core/Inc/function.h`
- Modify: `Core/Src/function.c`
- Modify: `Core/Src/main.c`

**Interfaces:**
- Produces: `volatile uint8_t CH3_buffer[CH1_ADC_BUFFER_SIZE]`.
- Produces: `volatile uint8_t CH4_buffer[CH1_ADC_BUFFER_SIZE]`.
- Produces: `volatile uint8_t CH5_buffer[CH1_ADC_BUFFER_SIZE]`.
- Produces: `volatile uint16_t digital_index`.
- Produces: `void digital_process(void)`.

- [x] **Step 1:** Declare and define the buffers, index, and function.
- [x] **Step 2:** Read PI3, PI2, and PG7 with `HAL_GPIO_ReadPin()` and store normalized 0/1 values at `digital_index`.
- [x] **Step 3:** Increment `digital_index` and wrap it to zero at `CH1_ADC_BUFFER_SIZE`.
- [x] **Step 4:** Add `HAL_TIM_PeriodElapsedCallback()` that calls `digital_process()` only for TIM2.
- [x] **Step 5:** Change initial TIM2 startup to `HAL_TIM_Base_Start_IT()` and change `set_scan_time()` to stop/start the interrupt form.

---

### Task 4: Verify the implementation

**Files:**
- Verify: all modified project files.

**Interfaces:**
- Consumes: Tasks 1 through 3.
- Produces: static evidence that all required mappings and synchronization calls are present.

- [x] **Step 1:** Run `tests/verify_digital_sampling.ps1` and require a pass.
- [x] **Step 2:** Confirm no input-capture/EXTI configuration and no ADC error callback were introduced.
- [x] **Step 3:** Confirm `function.h/.c` retain void APIs and contain no numeric `U` suffixes.
