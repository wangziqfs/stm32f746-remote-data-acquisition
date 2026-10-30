# Data send 工程可实施性复核设计

## 目标

复核 STM32F746-DISCO 数据发送工程的采集、PWM、数字输入和 USART6 传输链路，删除不参与正常功能的诊断型防御代码，并通过结构测试和 Debug 全量编译确认工程具备可构建性。

## 当前基线

- ADC3 使用 TIM2 TRGO 触发，扫描 PA0 和 PF10 两个模拟通道，DMA 循环采集。
- TIM2 同时在更新中断中采集 CH3 到 CH5 三路数字输入。
- TIM1 通道 1 使用 PWM 模式输出固定占空比波形。
- USART6 使用 PC6 和 PC7，发送采用 DMA2 Stream6 Channel5，接收采用单字节中断。
- 三份现有 PowerShell 结构测试均通过。
- 链接脚本将普通数据放在从 0x20010000 开始的 SRAM1，ADC 和 UART DMA 可以访问。
- 工程未启用 D-Cache，不需要额外的数据缓存维护。

## 删除范围

以下内容属于当前基础功能不需要的诊断型防御代码：

- `CH1_overrun_count` 和 `CH2_overrun_count` 变量及 ADC 回调中的重复就绪检测。
- `UART_drop_count`、`UART_error_count` 和 `UART_invalid_command_count` 变量及对应计数逻辑。
- `HAL_UART_ErrorCallback()` 中的中止和重新启动逻辑。
- `PWM_MIN_FREQUENCY`、`PWM_MAX_FREQUENCY` 以及 `PWM_process()` 的频率范围拦截。
- `Send_uart_start()` 和 UART 接收完成回调中只用于计数的 HAL 返回值分支。
- 对无效串口命令的计数；无效命令改为直接忽略。

## 保留范围

以下逻辑直接决定功能正确性，不作为防御代码删除：

- CubeMX 生成的时钟和外设初始化返回值检查以及 `Error_Handler()`。
- UART DMA 的 `UART_tx_busy` 状态，防止发送期间重写发送缓冲区。
- `HAL_UART_Transmit_DMA()` 成功判断；只有成功启动 DMA 后才设置忙状态并增加帧序号。
- HAL 全局回调中的 ADC3、TIM2 和 USART6 实例判断。
- ADC 半满和全满就绪标志，以及主循环对两个数据块的处理。
- TIM2 扫描时间切换时的停止、寄存器更新、更新标志清除和重新启动。
- 数字采样缓冲区索引回绕和串口发送周期判断。

## 数据流和行为

删除诊断变量后，采集和发送数据格式保持不变。ADC DMA 回调只设置对应半缓冲区的 CH1 和 CH2 就绪标志。主循环继续依次处理 CH1、CH2 和串口发送。UART 忙时本次周期直接跳过，不再统计丢帧；DMA 启动失败时不改变忙状态和帧序号，下一个发送周期继续尝试。UART 接收错误不再主动中止和恢复，基础版本依赖 HAL 正常接收流程。

## 测试和编译

1. 先修改现有结构测试，使其明确拒绝被删除的计数变量、PWM 范围检查和 UART 错误回调，并保留对必要 DMA 状态保护的检查。
2. 在修改生产代码前运行更新后的测试，确认测试因旧防御代码仍存在而失败。
3. 修改 `Core/Inc/function.h`、`Core/Src/function.c`、`Core/Inc/Send_uart.h` 和 `Core/Src/Send_uart.c`。
4. 重新运行全部结构测试，确认精简后的结构满足要求。
5. 使用 STM32CubeIDE 的 Debug 配置执行 clean build 或等价的全量构建，检查编译、链接和内存占用结果。
6. 若编译失败，按首个错误追踪根因，每次只修复一个问题并重新构建。

## 完成标准

- 诊断型防御变量、分支和 UART 错误回调已经删除。
- DMA 缓冲区保护、外设实例判断和初始化失败处理仍然存在。
- 原有采集、PWM、命令和数据帧行为不变。
- 三份结构测试全部通过。
- STM32CubeIDE Debug 全量编译和链接返回成功，且没有新增编译警告。
