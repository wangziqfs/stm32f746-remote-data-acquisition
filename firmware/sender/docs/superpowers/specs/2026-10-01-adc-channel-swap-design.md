# ADC3 通道交换设计

## 目标

将模拟通道映射调整为：CH1 使用 PF10/ADC3_IN8，CH2 使用 PA0/ADC3_IN0。

## 设计

- ADC3 规则序列 Rank 1 改为 ADC_CHANNEL_8，对应 CH1。
- ADC3 规则序列 Rank 2 改为 ADC_CHANNEL_0，对应 CH2。
- ADC3 继续使用双通道扫描、TIM2 TRGO 上升沿触发、非连续转换和循环 DMA。
- DMA 数据顺序仍为 Rank 1、Rank 2 交错排列，因此 CH1 继续读取偶数项，CH2 继续读取奇数项。
- CH1/CH2 处理函数、串口命令 A/B、通道掩码和数据帧载荷顺序保持不变。
- PA0 和 PF10 的模拟 GPIO 配置不变，只交换它们在 ADC3 规则序列中的顺序。

## 修改范围

- `tests/verify_microphone_sampling.ps1`
- `Data_send.ioc`
- `Core/Src/main.c`

## 验收条件

- 结构测试明确要求 ADC3_IN8 为 Rank 1、ADC3_IN0 为 Rank 2。
- 采集、数字通道和串口三份结构测试全部通过。
