# 三路数字通道同步采集设计

## 目标

在现有 ADC3 + TIM2 TRGO + DMA 循环采集基础上，增加三路数字输入同步采样：

- CH3：D7 / PI3
- CH4：D8 / PI2
- CH5：D4 / PG7

三路数字信号必须与CH1模拟采样使用相同时间轴，并随 `set_scan_time()` 的10 ms、5 ms、1 ms每格档位同步改变采样率。

## 实现方式

TIM2更新事件同时完成两件事：

1. 通过TRGO触发ADC3转换。
2. 通过TIM2更新中断调用 `HAL_TIM_PeriodElapsedCallback()`，读取PI3、PI2、PG7电平并写入数字采样缓冲区。

TIM2由 `HAL_TIM_Base_Start_IT()` 启动。`set_scan_time()` 使用 `HAL_TIM_Base_Stop_IT()` 和 `HAL_TIM_Base_Start_IT()`，确保切换扫描时间后数字采样中断继续运行。

## 数据结构

每路数字通道使用一个100点循环缓冲区，与CH1 ADC DMA缓冲区长度相同：

```c
volatile uint8_t CH3_buffer[CH1_ADC_BUFFER_SIZE];
volatile uint8_t CH4_buffer[CH1_ADC_BUFFER_SIZE];
volatile uint8_t CH5_buffer[CH1_ADC_BUFFER_SIZE];
volatile uint16_t digital_index;
```

每个元素保存0或1。映射为：

```text
CH3_buffer[n] = PI3电平
CH4_buffer[n] = PI2电平
CH5_buffer[n] = PG7电平
```

每次TIM2更新写入相同索引 `n`，随后索引递增，到100后回到0。ADC DMA也按每次TIM2触发写入一个样本，因此数字缓冲与ADC缓冲索引对应。

## 接口

在 `function.h/.c` 增加：

```c
void digital_process(void);
```

该函数由 `HAL_TIM_PeriodElapsedCallback()` 调用，完成一次三路GPIO采样。GPIO读取和缓冲写入都在中断内完成，不在主循环轮询。

## CubeMX配置

- PI3：GPIO_Input，No pull。
- PI2：GPIO_Input，No pull。
- PG7：GPIO_Input，No pull。
- TIM2 global interrupt：启用。
- TIM2继续使用内部时钟、PSC=107、TRGO=Update。

不配置定时器输入捕获，不改变PWM使用的TIM1，也不占用USART6引脚。

## 同步与边界

- 启动顺序：ADC DMA先启动，TIM2中断模式后启动。
- 初次启动和切换扫描时间时，在开启TIM2更新中断前清除遗留的更新标志，避免产生没有对应ADC触发的额外数字样本。
- TIM2更新时先产生ADC硬件触发，同时CPU进入更新中断；GPIO读取延迟只有中断响应时间，相对于20微秒的最快采样周期足够小。
- ADC半完成和完成回调仍分别对应0至49和50至99两个数据块。
- 数字缓冲区写入不执行滤波、边沿检测或压缩，后续发送协议直接选择对应半缓冲区。
- 外部数字信号必须限制在0至3.3 V范围。

## 验证

- 静态检查三路GPIO配置、TIM2中断启动、回调和缓冲区映射。
- 检查 `set_scan_time()` 切换后仍使用TIM2中断启动。
- 实机时分别给三路输入施加高低电平，观察对应缓冲区只出现0和1。
- 1 ms每格时采样周期20微秒，能够满足任务书不低于0.1 ms的跳变分辨率要求。
