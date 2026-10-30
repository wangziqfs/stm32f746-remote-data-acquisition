# USART6 Data and Command Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add USART6 communication that sends processed 50-point CH1-CH5 waveforms at 25 frames/s and receives A-H single-byte channel and scan-time commands.

**Architecture:** Existing sampling code produces stable processed CH1, CH2, and packed digital arrays. `Send_uart.c` owns command state, binary frame assembly, 40 ms scheduling, one-byte interrupt reception, and transmit DMA using an independent frame buffer. Cube-generated files configure USART6 on PC6/PC7 and DMA2 Stream6 without changing ADC3 DMA2 Stream0.

**Tech Stack:** STM32F746 HAL, STM32CubeIDE generated C, USART6, DMA2, PowerShell structural verification.

## Global Constraints

- Use PC6 as USART6_TX and PC7 as USART6_RX; describe pins by STM32 names rather than Arduino labels.
- Configure 115200 bit/s, 8 data bits, no parity, 1 stop bit, asynchronous full duplex, no flow control, oversampling by 16.
- Receive one byte with `HAL_UART_Receive_IT()` and transmit frames with `HAL_UART_Transmit_DMA()`.
- Keep ADC3 on DMA2 Stream0; use DMA2 Stream6/Channel 5 for USART6_TX.
- Use interrupt priority 1 for USART6 and DMA2 Stream6 so TIM2 and ADC DMA priority 0 remain higher.
- Send only processed 50-point data; never place raw `ADC_buffer` data in a UART frame.
- Commands A-E toggle CH1-CH5 through command-count parity; F, G, and H select 10 ms, 5 ms, and 1 ms.
- Application helper functions return `void`; application numeric constants do not use a `U` suffix.
- Shared ISR/main-loop state remains `volatile`.
- Do not transmit from ADC, DMA, or TIM2 callbacks.
- Do not add blocking UART transmission or `printf()` to the periodic path.
- Do not modify Git state or create commits.
- Do not compile the project during this implementation; verification is static only.

---

### Task 1: Add a failing USART structural verification script

**Files:**
- Create: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Consumes: `Data_send.ioc`, Cube-generated HAL files, `function.h/.c`, and `Send_uart.h/.c`.
- Produces: a repeatable static check for peripheral configuration, processed data, commands, framing, callbacks, and main-loop integration.

- [x] **Step 1: Create the structural test**

The script must load:

```powershell
$ioc = Get-Content -Raw "$root\Data_send.ioc"
$main = Get-Content -Raw "$root\Core\Src\main.c"
$msp = Get-Content -Raw "$root\Core\Src\stm32f7xx_hal_msp.c"
$itHeader = Get-Content -Raw "$root\Core\Inc\stm32f7xx_it.h"
$itSource = Get-Content -Raw "$root\Core\Src\stm32f7xx_it.c"
$halConfig = Get-Content -Raw "$root\Core\Inc\stm32f7xx_hal_conf.h"
$functionHeader = Get-Content -Raw "$root\Core\Inc\function.h"
$functionSource = Get-Content -Raw "$root\Core\Src\function.c"
$uartHeader = Get-Content -Raw "$root\Core\Inc\Send_uart.h"
$uartSource = Get-Content -Raw "$root\Core\Src\Send_uart.c"
```

Use `Require-Match` and `Reject-Match` helpers like the existing sampling tests. Require all of the following:

```text
PC6 -> USART6_TX and PC7 -> USART6_RX in IOC and MSP
USART6 baud 115200, 8N1, no flow control
HAL_UART_MODULE_ENABLED
DMA2 Stream6 Channel 5, memory increment, byte alignment, normal mode
USART6_IRQHandler and DMA2_Stream6_IRQHandler call the HAL handlers
USART6 and DMA2 Stream6 priority 1
CH1_data, CH2_data, and digital_data each contain 50 processed points
Send_uart_start/process/command_process/frame_build are declared and defined as void
commands A-E update channel_command_count and modulo 2 enable state
F/G/H call set_scan_time with SCAN_TIME_10MS/5MS/1MS
frame header 0xAA 0x55, 50 samples, 40 ms period, and no checksum field
HAL_UART_Receive_IT and HAL_UART_Transmit_DMA
main calls Send_uart_start once and Send_uart_process in the loop
```

Reject these patterns in `Send_uart.c`:

```text
ADC_buffer
HAL_UART_Transmit(
printf(
```

- [x] **Step 2: Run the new test and verify the red state**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File tests\verify_uart_communication.ps1
```

Expected: exit code 1 because USART6, processed waveform buffers, and `Send_uart.c/.h` do not exist yet.

---

### Task 2: Produce stable processed 50-point waveform buffers

**Files:**
- Modify: `Core/Inc/function.h`
- Modify: `Core/Src/function.c`
- Test: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Produces: `CH1_data[CHANNEL_POINTS_PER_BLOCK]`, `CH2_data[CHANNEL_POINTS_PER_BLOCK]`, `digital_data[CHANNEL_POINTS_PER_BLOCK]`, and `void digital_dataprocess(uint32_t start_index)`.
- Consumed by: `Send_uart_frame_build()` in Task 4.

- [x] **Step 1: Declare processed buffers**

Add to `function.h`:

```c
extern volatile uint16_t CH1_data[CHANNEL_POINTS_PER_BLOCK];
extern volatile uint16_t CH2_data[CHANNEL_POINTS_PER_BLOCK];
extern volatile uint8_t digital_data[CHANNEL_POINTS_PER_BLOCK];

void digital_dataprocess(uint32_t start_index);
```

- [x] **Step 2: Convert every analog sample to millivolts**

Define the three buffers in `function.c`. In each analog processing loop, preserve the raw-sample sum used by `CH1_average` or `CH2_average` and also write:

```c
CH1_data[i] = (uint16_t)(((uint32_t)raw_data * 3300) / 4095);
```

and equivalently for `CH2_data[i]`. `raw_data` is read from the correct interleaved ADC rank before the conversion. Keep the existing latest, average, voltage, and overrun behavior.

- [x] **Step 3: Pack synchronized digital samples**

Implement:

```c
void digital_dataprocess(uint32_t start_index)
{
  for (uint32_t i = 0; i < CHANNEL_POINTS_PER_BLOCK; i++)
  {
    digital_data[i] =
        (CH3_buffer[start_index + i] << 0) |
        (CH4_buffer[start_index + i] << 1) |
        (CH5_buffer[start_index + i] << 2);
  }
}
```

Call `digital_dataprocess(0)` when CH1 block 0 is processed and `digital_dataprocess(CHANNEL_POINTS_PER_BLOCK)` when CH1 block 1 is processed. This keeps digital data on the same TIM2-derived time axis as the corresponding analog block.

- [x] **Step 4: Run the existing acquisition tests**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File tests\verify_microphone_sampling.ps1
powershell -ExecutionPolicy Bypass -File tests\verify_digital_sampling.ps1
```

Expected: both exit code 0; adding processed buffers must not change ADC scan or digital sampling configuration.

---

### Task 3: Configure USART6, TX DMA, GPIO, and interrupt plumbing

**Files:**
- Modify: `Data_send.ioc`
- Modify: `Core/Inc/stm32f7xx_hal_conf.h`
- Modify: `Core/Inc/stm32f7xx_it.h`
- Modify: `Core/Src/main.c`
- Modify: `Core/Src/stm32f7xx_hal_msp.c`
- Modify: `Core/Src/stm32f7xx_it.c`
- Test: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Produces: global `UART_HandleTypeDef huart6`, `DMA_HandleTypeDef hdma_usart6_tx`, initialized USART6, and working HAL IRQ dispatch.
- Consumed by: `Send_uart.c` through `extern UART_HandleTypeDef huart6`.

- [x] **Step 1: Record USART6 in the IOC**

Add USART6 asynchronous mode, PC6 USART6_TX, PC7 USART6_RX, and these parameters:

```text
BaudRate=115200
WordLength=UART_WORDLENGTH_8B
StopBits=UART_STOPBITS_1
Parity=UART_PARITY_NONE
Mode=UART_MODE_TX_RX
HwFlowCtl=UART_HWCONTROL_NONE
OverSampling=UART_OVERSAMPLING_16
```

Add a USART6_TX DMA request using DMA2 Stream6, Channel 5, peripheral-to-memory direction replaced by `DMA_MEMORY_TO_PERIPH`, peripheral increment disabled, memory increment enabled, byte alignment on both sides, normal mode, and low priority. Enable USART6 and DMA2 Stream6 interrupts at preemption priority 1/subpriority 0. Keep ADC3 on DMA2 Stream0 priority 0.

- [x] **Step 2: Enable the HAL UART module**

Change `stm32f7xx_hal_conf.h` to:

```c
#define HAL_UART_MODULE_ENABLED
```

Do not enable the separate HAL USART driver; USART6 asynchronous mode uses the HAL UART API.

- [x] **Step 3: Add the USART6 handle and initializer**

In `main.c`, add:

```c
UART_HandleTypeDef huart6;
DMA_HandleTypeDef hdma_usart6_tx;
```

Declare and call `MX_USART6_UART_Init()` after `MX_DMA_Init()` and before application startup. Initialize exactly:

```c
huart6.Instance = USART6;
huart6.Init.BaudRate = 115200;
huart6.Init.WordLength = UART_WORDLENGTH_8B;
huart6.Init.StopBits = UART_STOPBITS_1;
huart6.Init.Parity = UART_PARITY_NONE;
huart6.Init.Mode = UART_MODE_TX_RX;
huart6.Init.HwFlowCtl = UART_HWCONTROL_NONE;
huart6.Init.OverSampling = UART_OVERSAMPLING_16;
```

Call `HAL_UART_Init(&huart6)` and route failure to the existing `Error_Handler()`.

- [x] **Step 4: Add MSP GPIO and DMA configuration**

In the USART6 branch of `HAL_UART_MspInit()`:

```c
__HAL_RCC_USART6_CLK_ENABLE();
__HAL_RCC_GPIOC_CLK_ENABLE();

GPIO_InitStruct.Pin = GPIO_PIN_6 | GPIO_PIN_7;
GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
GPIO_InitStruct.Pull = GPIO_NOPULL;
GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
GPIO_InitStruct.Alternate = GPIO_AF8_USART6;
HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

hdma_usart6_tx.Instance = DMA2_Stream6;
hdma_usart6_tx.Init.Channel = DMA_CHANNEL_5;
hdma_usart6_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
hdma_usart6_tx.Init.PeriphInc = DMA_PINC_DISABLE;
hdma_usart6_tx.Init.MemInc = DMA_MINC_ENABLE;
hdma_usart6_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
hdma_usart6_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
hdma_usart6_tx.Init.Mode = DMA_NORMAL;
hdma_usart6_tx.Init.Priority = DMA_PRIORITY_LOW;
hdma_usart6_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
```

Initialize it, link it with `__HAL_LINKDMA(uartHandle, hdmatx, hdma_usart6_tx)`, and enable USART6 IRQ priority 1. Deinitialization disables the clock, deinitializes PC6/PC7 and TX DMA, and disables USART6 IRQ.

- [x] **Step 5: Add DMA and USART IRQ dispatch**

Enable DMA2 Stream6 priority 1 in `MX_DMA_Init()`. Add prototypes and handlers:

```c
void DMA2_Stream6_IRQHandler(void)
{
  HAL_DMA_IRQHandler(&hdma_usart6_tx);
}

void USART6_IRQHandler(void)
{
  HAL_UART_IRQHandler(&huart6);
}
```

- [x] **Step 6: Run the USART test and inspect remaining failures**

Run the UART structural test. Expected: peripheral, GPIO, DMA, HAL module, and IRQ checks pass; `Send_uart.c/.h`, commands, frames, and main integration still fail.

---

### Task 4: Implement the UART application module

**Files:**
- Create: `Core/Inc/Send_uart.h`
- Create: `Core/Src/Send_uart.c`
- Test: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Consumes: `huart6`, `CH1_data`, `CH2_data`, `digital_data`, `CHANNEL_POINTS_PER_BLOCK`, `set_scan_time()`, and scan-time macros.
- Produces: `Send_uart_start()`, `Send_uart_process()`, `Send_uart_command_process()`, `Send_uart_frame_build()`, channel state, scan-time code, and communication counters.

- [x] **Step 1: Define the public header**

`Send_uart.h` must contain an include guard, `stm32f7xx_hal.h`, and:

```c
#define UART_CHANNEL_COUNT          5
#define UART_SEND_INTERVAL          40
#define UART_TX_BUFFER_SIZE         260
#define UART_FRAME_HEADER_0         0xAA
#define UART_FRAME_HEADER_1         0x55
#define UART_FRAME_TYPE_DATA        0x01

#define UART_SCAN_TIME_10MS         0
#define UART_SCAN_TIME_5MS          1
#define UART_SCAN_TIME_1MS          2

extern volatile uint32_t channel_command_count[UART_CHANNEL_COUNT];
extern volatile uint8_t channel_enable[UART_CHANNEL_COUNT];
extern volatile uint32_t UART_drop_count;
extern volatile uint32_t UART_error_count;
extern volatile uint32_t UART_invalid_command_count;
extern volatile uint8_t UART_scan_time_code;

void Send_uart_start(void);
void Send_uart_process(void);
void Send_uart_command_process(uint8_t command);
void Send_uart_frame_build(void);
```

- [x] **Step 2: Define private state**

In `Send_uart.c`, include `Send_uart.h`, `function.h`, and `main.h`; declare `extern UART_HandleTypeDef huart6`. Define public state initialized to zero plus private state:

```c
static uint8_t UART_rx_data;
static uint8_t UART_tx_buffer[UART_TX_BUFFER_SIZE];
static uint16_t UART_tx_length;
static uint16_t UART_sequence;
static uint32_t UART_last_send;
static volatile uint8_t UART_tx_busy;
```

The frame contains no checksum or CRC routine and ends immediately after the payload.

- [x] **Step 3: Implement A-H commands**

`Send_uart_command_process()` must use this exact behavior:

```c
if ((command >= 'A') && (command <= 'E'))
{
  uint32_t channel = command - 'A';
  channel_command_count[channel]++;
  channel_enable[channel] = channel_command_count[channel] % 2;
}
else if (command == 'F')
{
  UART_scan_time_code = UART_SCAN_TIME_10MS;
  set_scan_time(SCAN_TIME_10MS);
}
else if (command == 'G')
{
  UART_scan_time_code = UART_SCAN_TIME_5MS;
  set_scan_time(SCAN_TIME_5MS);
}
else if (command == 'H')
{
  UART_scan_time_code = UART_SCAN_TIME_1MS;
  set_scan_time(SCAN_TIME_1MS);
}
else
{
  UART_invalid_command_count++;
}
```

- [x] **Step 4: Build the variable-length processed frame**

Use these byte offsets:

```text
0: 0xAA
1: 0x55
2: type 0x01
3-4: sequence, little endian
5: channel mask
6: scan-time code
7: sample count 50
8-9: payload length, little endian
10...: payload
the frame ends immediately after the payload
```

Build `channel_mask` from `channel_enable[0..4]`. Append CH1 and CH2 as 50 little-endian 16-bit millivolt values only when their bits are enabled. If any digital channel is enabled, calculate:

```c
digital_mask =
    (channel_enable[2] << 0) |
    (channel_enable[3] << 1) |
    (channel_enable[4] << 2);
```

Append 50 bytes of `digital_data[i] & digital_mask`. Set payload length and assign `UART_tx_length` directly from the final index. At the maximum, the final index must equal `UART_TX_BUFFER_SIZE` and never exceed it.

- [x] **Step 5: Implement nonblocking startup and scheduling**

`Send_uart_start()` stores `HAL_GetTick()` and arms one-byte reception:

```c
UART_last_send = HAL_GetTick();
HAL_UART_Receive_IT(&huart6, &UART_rx_data, 1);
```

`Send_uart_process()` uses wrap-safe tick subtraction. Before 40 ms it returns. On each deadline, update the deadline once. If `UART_tx_busy` is nonzero, increment `UART_drop_count` and return. Otherwise build a frame and call `HAL_UART_Transmit_DMA()`. Set busy and increment `UART_sequence` only when HAL returns `HAL_OK`; otherwise increment `UART_error_count`.

- [x] **Step 6: Implement USART6 callbacks**

Implement callbacks guarded by `huart->Instance == USART6`:

```c
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART6)
  {
    Send_uart_command_process(UART_rx_data);
    HAL_UART_Receive_IT(&huart6, &UART_rx_data, 1);
  }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART6)
  {
    UART_tx_busy = 0;
  }
}
```

The UART error callback increments `UART_error_count`, clears the busy flag, aborts the USART6 receive state with `HAL_UART_AbortReceive()`, and rearms one-byte interrupt reception. Do not add an ADC error callback.

- [x] **Step 7: Run the USART test and inspect remaining failures**

Expected: module, commands, frame, DMA API, and callback checks pass; only main startup/loop integration may remain.

---

### Task 5: Integrate the module and run final static verification

**Files:**
- Modify: `Core/Src/main.c`
- Test: `tests/verify_uart_communication.ps1`
- Test: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_digital_sampling.ps1`

**Interfaces:**
- Consumes: all earlier tasks.
- Produces: a fully wired main-loop communication path.

- [x] **Step 1: Include and start the UART module**

Add:

```c
#include "Send_uart.h"
```

After ADC DMA, TIM2, and PWM startup, call:

```c
Send_uart_start();
```

- [x] **Step 2: Schedule UART work from the main loop**

Keep the existing ordering and add UART last:

```c
CH1_process();
CH2_process();
Send_uart_process();
```

This ensures the UART frame sees the most recently processed CH1, CH2, and packed digital waveform arrays.

- [x] **Step 3: Run all structural tests**

Run:

```powershell
powershell -ExecutionPolicy Bypass -File tests\verify_uart_communication.ps1
powershell -ExecutionPolicy Bypass -File tests\verify_microphone_sampling.ps1
powershell -ExecutionPolicy Bypass -File tests\verify_digital_sampling.ps1
```

Expected: all three scripts exit 0.

- [x] **Step 4: Run final stale-symbol and callback checks**

Search the complete source tree and require:

```text
No HAL_UART_Transmit( blocking call
No printf( in Send_uart.c
No ADC_buffer reference in Send_uart.c
No Send_uart call in HAL_ADC_ConvHalfCpltCallback, HAL_ADC_ConvCpltCallback, or HAL_TIM_PeriodElapsedCallback
Exactly one HAL_UART_RxCpltCallback, HAL_UART_TxCpltCallback, and HAL_UART_ErrorCallback
DMA2 Stream0 remains linked to ADC3
DMA2 Stream6 is linked only to USART6 TX
```

Use `rg -n` for this inspection and report any match that violates the list. Do not compile.
