# Data send 工程可实施性复核实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 删除不参与基础功能的诊断型防御代码，同时保留 DMA 和 HAL 回调所需的状态协调，并完成结构测试和 STM32CubeIDE Debug 全量编译。

**Architecture:** 不改变 ADC、TIM、PWM、GPIO 或 UART 的数据流和公开函数。先用现有 PowerShell 结构测试定义需要删除和需要保留的代码边界，再精简 `function` 与 `Send_uart` 模块，最后通过完整结构测试和目标工程编译验证。

**Tech Stack:** STM32F746NGHx、STM32 HAL、C、STM32CubeIDE、GNU Arm Embedded Toolchain、PowerShell。

## Global Constraints

- 不执行 Git 命令，不创建分支或提交。
- 不修改数据帧协议、串口命令、引脚映射或采样时间定义。
- 保留 `UART_tx_busy`、DMA 启动成功判断和 HAL 回调实例判断。
- 保留 CubeMX 生成的初始化返回值检查和 `Error_Handler()`。
- 所有源文件修改使用 `apply_patch`。
- 每次修复只针对当前失败原因，不进行无关重构。

---

### Task 1: 用结构测试定义精简边界

**Files:**
- Modify: `tests/verify_microphone_sampling.ps1`
- Modify: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Consumes: `Core/Inc/function.h`、`Core/Src/function.c`、`Core/Inc/Send_uart.h`、`Core/Src/Send_uart.c` 的源文本。
- Produces: 能够拒绝诊断型防御代码、同时确认必要 DMA 状态保护存在的静态结构测试。

- [ ] **Step 1: 为采集和 PWM 增加拒绝规则**

在 `tests/verify_microphone_sampling.ps1` 的现有 `Reject-Match` 区域加入：

```powershell
Reject-Match ($functionHeader + $functionSource) 'CH[12]_overrun_count' 'ADC overrun diagnostic counters must be removed'
Reject-Match ($functionHeader + $functionSource) 'PWM_MIN_FREQUENCY|PWM_MAX_FREQUENCY' 'PWM frequency guard constants must be removed'
Reject-Match $functionSource 'frequency\s*<|frequency\s*>' 'PWM_process must not reject the caller supplied frequency'
```

- [ ] **Step 2: 调整 UART 测试**

删除 `tests/verify_uart_communication.ps1` 中要求 `HAL_UART_ErrorCallback` 和 `HAL_UART_AbortTransmit` 的两条 `Require-Match`，加入：

```powershell
Require-Match $uartSource 'if\s*\(\s*UART_tx_busy\s*!=\s*0\s*\)' 'UART DMA buffer busy guard is missing'
Require-Match $uartSource 'HAL_UART_Transmit_DMA[\s\S]*==\s*HAL_OK' 'UART DMA success gate is missing'
Reject-Match ($uartHeader + $uartSource) 'UART_drop_count|UART_error_count|UART_invalid_command_count' 'UART diagnostic counters must be removed'
Reject-Match $uartSource 'HAL_UART_ErrorCallback' 'UART error recovery callback must be removed'
Reject-Match $uartSource 'HAL_UART_AbortTransmit|HAL_UART_AbortReceive' 'UART abort based recovery must be removed'
Reject-Match $uartSource 'HAL_UART_Receive_IT[\s\S]{0,80}HAL_OK' 'UART receive return-value diagnostic branch must be removed'
```

- [ ] **Step 3: 运行更新后的目标测试并确认失败**

Run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\verify_microphone_sampling.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests\verify_uart_communication.ps1
```

Expected: 两个脚本均返回非零；失败信息明确指出旧的 overrun、PWM 范围或 UART 诊断代码仍然存在。

---

### Task 2: 精简 ADC 和 PWM 模块

**Files:**
- Modify: `Core/Inc/function.h`
- Modify: `Core/Src/function.c`
- Test: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_digital_sampling.ps1`

**Interfaces:**
- Consumes: ADC DMA 半满和全满 HAL 回调、`PWM_process(uint32_t frequency)`。
- Produces: 不带诊断计数和范围拦截的采集及 PWM 实现；函数签名和正常行为不变。

- [ ] **Step 1: 删除公开诊断定义**

从 `Core/Inc/function.h` 删除：

```c
#define PWM_MIN_FREQUENCY         100
#define PWM_MAX_FREQUENCY         10000
extern volatile uint32_t CH1_overrun_count;
extern volatile uint32_t CH2_overrun_count;
```

- [ ] **Step 2: 删除诊断变量和范围判断**

从 `Core/Src/function.c` 删除两个 overrun 变量定义，并将 `PWM_process()` 精简为：

```c
void PWM_process(uint32_t frequency)
{
  PWM_set_frequency(frequency);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
}
```

- [ ] **Step 3: 精简 ADC 回调**

将两个 ADC 回调保留实例判断和标志赋值，删除重复就绪检测及计数：

```c
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC3)
  {
    CH1_block0_ready = 1;
    CH2_block0_ready = 1;
  }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC3)
  {
    CH1_block1_ready = 1;
    CH2_block1_ready = 1;
  }
}
```

- [ ] **Step 4: 运行采集相关测试**

Run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\verify_microphone_sampling.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests\verify_digital_sampling.ps1
```

Expected: 两个脚本均输出 `PASS` 并返回 0。

---

### Task 3: 精简 USART6 模块

**Files:**
- Modify: `Core/Inc/Send_uart.h`
- Modify: `Core/Src/Send_uart.c`
- Test: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Consumes: `Send_uart_start()`、`Send_uart_process()` 和三个 HAL UART 完成回调入口。
- Produces: 协议不变、无诊断计数及错误恢复回调、仍保护 DMA 发送缓冲区的 USART6 实现。

- [ ] **Step 1: 删除 UART 诊断变量声明和定义**

从头文件和源文件删除：

```c
UART_drop_count
UART_error_count
UART_invalid_command_count
```

- [ ] **Step 2: 简化命令和接收启动**

删除无效命令的 `else` 计数分支；将启动函数改为：

```c
void Send_uart_start(void)
{
  UART_last_send = HAL_GetTick();
  HAL_UART_Receive_IT(&huart6, &UART_rx_data, 1);
}
```

- [ ] **Step 3: 保留必要发送状态但删除统计**

在 `Send_uart_process()` 中，UART 忙时直接返回；DMA 成功启动时仍设置忙状态并增加序号；失败时不做额外处理：

```c
if (UART_tx_busy != 0)
{
  return;
}

Send_uart_frame_build();

if (HAL_UART_Transmit_DMA(&huart6, UART_tx_buffer, UART_tx_length) == HAL_OK)
{
  UART_tx_busy = 1;
  UART_sequence++;
}
```

- [ ] **Step 4: 简化接收回调并删除错误回调**

接收完成回调在处理命令后直接重新启动单字节中断接收：

```c
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART6)
  {
    Send_uart_command_process(UART_rx_data);
    HAL_UART_Receive_IT(&huart6, &UART_rx_data, 1);
  }
}
```

完整删除 `HAL_UART_ErrorCallback()`；保留发送完成回调清除 `UART_tx_busy`。

- [ ] **Step 5: 运行 UART 测试**

Run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\verify_uart_communication.ps1
```

Expected: 输出 `PASS: USART6 processed-data communication structure verified.` 并返回 0。

---

### Task 4: 全量静态回归验证

**Files:**
- Test: `tests/verify_digital_sampling.ps1`
- Test: `tests/verify_microphone_sampling.ps1`
- Test: `tests/verify_uart_communication.ps1`

**Interfaces:**
- Consumes: 精简后的所有用户功能源文件和 IOC 配置。
- Produces: 三个采集与通信子系统的静态回归结果。

- [ ] **Step 1: 运行全部结构测试**

Run:

```powershell
$scripts = Get-ChildItem -LiteralPath tests -Filter '*.ps1' | Sort-Object Name
foreach ($script in $scripts) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $script.FullName
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
```

Expected: 三个脚本各输出一条 `PASS`，命令返回 0。

- [ ] **Step 2: 扫描已删除模式**

Run:

```powershell
rg -n 'CH[12]_overrun_count|UART_(drop|error|invalid_command)_count|HAL_UART_ErrorCallback|HAL_UART_Abort|PWM_(MIN|MAX)_FREQUENCY' Core tests
```

Expected: 生产代码中没有匹配；测试文件中只允许出现拒绝这些模式的规则。

---

### Task 5: STM32CubeIDE Debug 全量编译

**Files:**
- Read: `.project`
- Read: `.cproject`
- Generated by build: `Debug/`

**Interfaces:**
- Consumes: STM32CubeIDE Debug 配置、GNU Arm 编译器和链接脚本。
- Produces: `Data_send.elf`、`.map`、`.hex` 或 IDE 配置生成的等价构建产物及完整构建日志。

- [ ] **Step 1: 定位 STM32CubeIDE 构建入口**

Run:

```powershell
$searchRoots = @(
  'C:\ST',
  'D:\ST',
  'C:\Program Files\STMicroelectronics',
  'D:\Program Files\STMicroelectronics',
  "$env:USERPROFILE\ST"
)
foreach ($root in $searchRoots) {
  if (Test-Path -LiteralPath $root) {
    Get-ChildItem -LiteralPath $root -Recurse -File -ErrorAction SilentlyContinue |
      Where-Object { $_.Name -in @('headless-build.bat', 'stm32cubeidec.exe', 'STM32CubeIDE.exe', 'arm-none-eabi-gcc.exe') } |
      Select-Object -ExpandProperty FullName
  }
}
```

Expected: 找到 STM32CubeIDE 命令行构建入口或 IDE 可执行文件及随附 GNU Arm 工具链。

- [ ] **Step 2: 执行 Debug clean build**

优先使用发现的 `headless-build.bat` 或 `stm32cubeidec.exe` 对 `Data_send/Debug` 执行 clean build；如果安装版本只提供图形界面，则在 STM32CubeIDE 中导入当前工程，选择 Debug 配置并执行 `Project > Clean` 后 `Project > Build Project`。

Expected: 构建进程返回 0，编译器和链接器无错误，构建摘要显示 0 errors。

- [ ] **Step 3: 检查构建产物和内存区域**

Run:

```powershell
Get-ChildItem -LiteralPath Debug -File |
  Where-Object { $_.Extension -in @('.elf', '.map', '.hex', '.bin') } |
  Select-Object Name, Length, LastWriteTime
rg -n '^\.bss|^\.data|0x2001' Debug\*.map
```

Expected: ELF 和 map 文件存在且时间为本次构建；可写数据位于从 `0x20010000` 开始的 SRAM1 区域。

- [ ] **Step 4: 最终复验**

再次运行 Task 4 的全部结构测试，并读取完整编译输出。只有两者均成功时才报告工程通过可构建性复核；如缺少本机 STM32CubeIDE 或 GNU Arm 工具链，则明确报告环境阻塞，不把静态测试结果描述为编译成功。
