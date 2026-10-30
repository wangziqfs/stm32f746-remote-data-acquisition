# PWM 输出与 CH1 扫描时间调整设计

## 目标

在现有 CH1 电位器 ADC3 DMA 循环采集基础上增加两项能力：

1. 使用 PA8/TIM1_CH1 输出 100 Hz～10 kHz、约 50% 占空比的矩形波。
2. 通过扫描时间参数切换 CH1 的 10 ms、5 ms、1 ms 每格档位；每格保持 50 个采样点。

本次不增加串口数据帧、CH2、数字通道或动态占空比控制。

## 硬件与时钟

- PWM 输出引脚：Arduino D10，对应 PA8/TIM1_CH1。
- TIM1 输入时钟：216 MHz。
- TIM1 预分频：PSC=215，计数频率为 1 MHz。
- ADC 触发定时器：TIM2，输入时钟为 108 MHz。
- TIM2 预分频：PSC=107，计数频率为 1 MHz。
- ADC3 继续由 TIM2 TRGO Update 上升沿触发，DMA 保持循环模式。

## 对外接口

接口继续放在 `Core/Inc/function.h`，实现放在 `Core/Src/function.c`：

```c
void set_scan_time(uint32_t scan_time);

void CH2_process(uint32_t frequency);
void PWM_set_frequency(uint32_t frequency);
void PWM_stop(void);
```

`set_scan_time()` 对所有采集通道生效，接受每格扫描时间，合法值为 10000、5000、1000 微秒。TIM2 的 PSC 固定为107，函数按照每格50点计算 ARR：

```text
ARR = scan_time / 50 - 1
```

对应关系：

| 扫描时间 | 采样周期 | 采样率 | TIM2 ARR |
|---:|---:|---:|---:|
| 10 ms/格 | 200 us | 5 kHz | 199 |
| 5 ms/格 | 100 us | 10 kHz | 99 |
| 1 ms/格 | 20 us | 50 kHz | 19 |

调用端使用已定义的三个扫描时间常量。接口采用 `void` 返回值，不向上传递 HAL 状态。

PWM 接口接受100～10000 Hz。TIM1 使用1 MHz计数频率，计算：

```text
period_counts = 1000000 / frequency
ARR = period_counts - 1
CCR1 = period_counts / 2
```

非法频率不修改输出。`CH2_process()` 设置频率后启动TIM1_CH1；`PWM_set_frequency()` 在运行期间更新 ARR/CCR1；`PWM_stop()` 停止输出。接口不向上传递 HAL 状态。

最终 PWM C 接口同样采用 `HAL_StatusTypeDef` 返回值：

```c
void CH2_process(uint32_t frequency);
void PWM_set_frequency(uint32_t frequency);
void PWM_stop(void);
```

## 运行流程

初始化顺序为：GPIO、DMA、ADC3、TIM2、TIM1，然后启动ADC DMA、启动TIM2、以1 kHz启动PWM。

扫描时间切换时：

1. 停止TIM2。
2. 写入固定PSC=107和新ARR。
3. 产生更新事件，使预分频与自动重装载值立即生效。
4. 清零TIM2计数器。
5. 重新启动TIM2。

ADC DMA不停止，仍保持等待TIM2下一次TRGO触发。DMA缓冲区和已完成块标志不清零，避免切档时丢弃已经完整采集的数据块。

PWM调频时更新TIM1的ARR与CCR1，并产生更新事件。占空比保持尽可能接近50%；奇数计数周期会有一个计数的舍入误差。

## CubeMX/CubeIDE 配置

新增 TIM1：

- PA8：TIM1_CH1。
- PWM Generation CH1。
- PSC=215。
- 初始 ARR=999，对应1 kHz。
- Pulse=500。
- Counter Mode=Up。
- Clock Division=DIV1。
- Auto-reload preload=Enable。
- PWM Mode 1，高电平有效，Fast Mode Disable。

同时更新 `Data_send.ioc`，使重新生成代码时不会丢失TIM1和PA8配置。

## 验证

- 静态检查新增接口、TIM1初始化和启动顺序。
- 编译整个工程并检查零错误。
- 核算TIM2三档ARR与采样率。
- 核算PWM的100 Hz、1 kHz、10 kHz边界参数。
- 实机时用示波器测量PA8：默认约1 kHz、50%占空比；分别调用边界频率检查输出。
- 调用三档扫描时间后观察TIM2寄存器ARR分别为199、99、19，并确认ADC DMA持续更新。
