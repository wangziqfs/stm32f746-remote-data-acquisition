# xiansd 显示端配置检查报告

检查日期：2026-10-28。工程：C:/New Folder/xiansd。

结论：主要外设参数与此前实测显示端一致，可以作为5.4迁移底座。当前仍是图形模板，尚未接入远程采集显示业务；有几处配置和生成代码需要补齐。按用户最新要求，新界面由用户亲自用GUIBuilder编辑，本次没有改动窗口和任何工程源码，也没有连接或烧录板子。

检查方法：读取IOC、实际生成代码、emWin移植文件和IAR配置；与已实测显示工程对照。将新工程复制到独立检查目录后，使用IARBuild构建xiansd配置，结果0错误、0警告。编译通过仅说明当前模板可构建，不代表串口采集、触摸和新页面已上板通过。

## 已正确的内容

|项目|核对结果|
|---|---|
|版本|CubeMX 5.4.0、STM32Cube FW_F7 V1.15.0、EWARM V8.32|
|CPU和总线|HSE25MHz，PLL25/400/2，CPU/HCLK200MHz，APB1 50MHz、APB2 100MHz|
|LCD时钟|PLLSAI384/5/8，LCD9.6MHz|
|FMC控制器|Bank1、列8/行12、16位、4内部Bank、CAS3、HCLK/2、读突发开、读管线0|
|FMC时序|2/7/4/7/3/2/2，与原实测控制器设置一致；地址/数据/控制引脚一致|
|LTDC|480×272、RGB565、单图层、FB=0xC0000000；水平41/13/480/32，垂直10/2/272/2|
|屏幕使能|PI12 LCD_DISP与PK3 LCD_BL_CTRL，初始High|
|触摸总线|I2C3 PH7/PH8，PCLK1时钟，Timing=0x00C0EAFF|
|串口基础参数|USART6 PC6/PC7，115200、8N1、收发模式、无流控|
|RTOS|CMSIS_V1，默认任务4096栈元素、32KiB堆、栈溢出检查2，HAL时基TIM6|
|CRC|已启用且main中调用MX_CRC_Init|
|图形库|STemWin、GUIBuilder启用、M565、16位、1层、SDRAM1_BANK1|
|现有GUI OS配套|GUI_OS=1、GUI_X_OS.c与OS版CM7库相互配套，不是缺少库或选错ABI|

## 应在CubeMX补齐或调整

### 1. USART6接收DMA与中断尚未配置

证据：xiansd.ioc没有USART6接收DMA配置，也没有USART6_IRQn、DMA2_Stream1_IRQn启用项；Core/Src/stm32f7xx_hal_msp.c的USART6初始化只配置时钟和引脚，没有DMA初始化和链接，stm32f7xx_it.c没有这两路处理函数。DMA2D不是USART6接收DMA。

操作：Connectivity → USART6 → DMA Settings → Add USART6_RX，选择DMA2_Stream1 / Channel5、Peripheral to Memory、Circular；Peripheral increment Disabled、Memory increment Enabled；两端宽度Byte，Priority High、FIFO Disabled。

在NVIC开启USART6 global interrupt与DMA2 stream1 global interrupt，抢占优先级均6、子优先级0。重新生成后，后续接回驱动时统一句柄和中断归属，不能再叠加旧scope_port.c中的同名中断定义。

### 2. Graphics的DMA2D加速目前开启

证据：xiansd.ioc:56，GRAPHICS.DMA2D_Graphics-STemWin=1，生成的STemwin_wrapper.c确实使用DMA2D加速。

如果继续采用之前已实测的CPU绘图、独立GUI画布和Scope_Present换屏，建议在Graphics/STemWin中先将DMA2D Graphics/加速设为Disabled。DMA2D外设本身是否保留可以在合并图形驱动时统一决定。当前加速模板不是无法构建，而是与原移植层的架构不同，不应直接混入两套实现。

### 3. 清理默认开启的非显示业务外设

main.c:151起仍调用ADC3、DCMI、ETH、I2C1、QUADSPI、RTC、SAI2、SDMMC1、SPDIFRX、SPI2、TIM1/2/3/5/8/12、USART1等；默认任务还先初始化FATFS与USB_HOST。

当前基础题显示业务不使用这些功能，可在CubeMX逐项关闭。保留GPIO、RCC、SYS、FMC、LTDC、I2C3、USART6、接收DMA、CRC、FreeRTOS与Graphics；保留用于HAL时基的TIM6。这项清理主要减少无用初始化与维护负担，不是说所有默认引脚当前都冲突。

### 4. GUIBuilder根窗口尺寸需要改为480×272

STemWin/App/WindowDLG.c:52仍是800×480的Window根窗口，而屏幕硬件已经正确配成480×272。用户稍后亲自编辑界面时，先选根窗口Window，设置xPos=0、yPos=0、xSize=480、ySize=272，再放置控件。本次未替用户编辑窗口。

## 应在生成后统一接入，不能只改界面选项

### 5. GUI内存仍只有10KiB，且分配在默认内部RAM

xiansd.ioc:60的GUI_Num_KBYTES=10；STemWin/Target/GUIConf.c:58为GUI_NUMBYTES=1024×10，:68为static U32 extMem[...]，:87将该数组交给GUI_ALLOC_AssignMemory。

注意：extMem只是数组名，没有地址段或链接安排时，并不意味着它在外部SDRAM。当前ICF把普通readwrite放在0x20000000开始的内部RAM。

正式显示页建议沿用实测的512KiB GUI heap，放在SDRAM的0xC0100000。不能仅在CubeMX把10改成512就结束：生成模板会随之申请512KiB静态内部数组，超过片内RAM容量，需要同时调整GUI_X_Config或链接段。这里补充明确上一份配置清单中512KiB目标值所需的代码配套条件。

### 6. SDRAM刷新计数仍为模板值1656

STemWin/Target/HW_Init.c:63定义REFRESH_COUNT=1656，:244实际用它配置SDRAM。FMC本身的CAS与时序均正确，但上电刷新计数没有随200MHz/HCLK÷2一起采用原实测设置。

后续改为与100MHz SDRAM时钟配套的原实测0x0603（1539），保留初始化时的时钟使能、等待、预充电、自动刷新和CAS3模式寄存器。此项在代码中处理，重生成后也需保留，不是让用户重新设置所有FMC控制器参数。

### 7. 正式业务、旧HAL串口兼容与内存布局尚未接入

STemWin/App/GUI_App.c:52的GRAPHICS_MainTask目前创建空白Window，绘制Hello world!后GUI_Delay循环；没有原项目的协议解析、通道控制、真实采样数据和触摸桥接。用户自己设计新页面是当前安排，这里不把模板当成配置错误。

接入时需要：

- 适配F7 V1.15.0没有HAL_UARTEx_ReceiveToIdle_DMA这一事实，使用该版本兼容的循环DMA+USART IDLE处理，并保留NDTR去重与接收恢复逻辑。
- 统一CubeMX的HW_Init.c、STemwin_wrapper.c、GUIConf.c、GUI_X_OS.c与原驱动，保持一套SDRAM/LTDC初始化、一套GUI_X/LCD_X定义、一套换屏机制。
- 保留双缓冲0xC0000000 / 0xC003FC00、GUI画布0xC0080000和GUI堆0xC0100000的互不重叠布局，或在迁移时明确采用一套经过验证的新布局。
- 现ICF没有.scope_dma专用段；接回原DMA缓冲时补齐0x20040000专用SRAM段，避免放进DMA不能访问的DTCM。替换SRAM布局前相应限制普通RAM区域，避免重叠。
- 缓存与SDRAM MPU初始化尚未接回；沿用已实测的I-cache开、D-cache关和SDRAM区域配置。
- 当前GUI_OS=1与OS版库是配套的，可以暂时保留。后续可选择沿用此模板或统一到原单GUI任务移植，不能仅把GUI_OS宏改成0却继续混用另一套库、端口和驱动。

## 建议接下来的顺序

先补USART6 DMA/中断，并清理不需要的外设；保留已正确的时钟、LTDC、FMC、I2C3和串口参数。随后由用户在GUIBuilder中把根窗口改为480×272并编辑页面。GUI堆、刷新计数、旧HAL适配和正式业务在代码接入阶段一起处理，再构建和上板验证。

本次独立构建日志：C:/New Folder/ceju/tmp/xiansd-config-review-20261028/iar-review.log。检查结果和原文件SHA256在同目录review-result.json、baseline.json。
