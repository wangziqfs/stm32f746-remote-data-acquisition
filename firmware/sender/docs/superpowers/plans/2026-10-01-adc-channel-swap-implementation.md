# ADC3 Channel Swap Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Change CH1 to PF10/ADC3_IN8 and CH2 to PA0/ADC3_IN0 without changing DMA indexing or the UART protocol.

**Architecture:** Swap ADC3 regular sequence ranks so rank 1 remains the software CH1 slot and rank 2 remains the software CH2 slot. Preserve the two-channel interleaved circular DMA layout and all public application interfaces.

**Tech Stack:** STM32F746 HAL, STM32CubeIDE IOC configuration, PowerShell structural tests.

## Global Constraints

- CH1 is ADC3_IN8 on PF10 at regular rank 1.
- CH2 is ADC3_IN0 on PA0 at regular rank 2.
- TIM2 triggering, DMA circular mode, scan timing, serial commands, and frame format do not change.
- Do not use Git commands or create commits.

---

### Task 1: Change the structural expectation

**Files:**
- Modify: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_microphone_sampling.ps1`

- [ ] Require ADC_CHANNEL_8 at rank 1 and ADC_CHANNEL_0 at rank 2 in both IOC and `main.c`.
- [ ] Run the test and confirm it fails because the production configuration still uses the old order.

### Task 2: Swap the ADC3 regular sequence

**Files:**
- Modify: `Data_send.ioc`
- Modify: `Core/Src/main.c`

- [ ] Set the first IOC conversion to ADC_CHANNEL_8 and the second to ADC_CHANNEL_0.
- [ ] Configure ADC_CHANNEL_8 as ADC_REGULAR_RANK_1 and ADC_CHANNEL_0 as ADC_REGULAR_RANK_2 in `MX_ADC3_Init()`.
- [ ] Run all three structural tests and require zero failures.

