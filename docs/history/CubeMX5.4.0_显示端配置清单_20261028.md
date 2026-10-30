# 显示端迁移到STM32CubeMX 5.4.0：配置清单

日期：2026-10-28。对象：STM32F746G-DISCO上的基础题显示端。下面参数取自当前已联调通过的显示工程实际初始化代码；不把旧IOC中未使用的外设全部迁移。

本文是配置指导，尚未生成、编译或烧录5.4.0新工程。当前运行固件仍是之前实测版。

## 1. 工程和版本

- New Project → Board Selector → STM32F746G-DISCO（部分列表显示32F746GDISCOVERY），芯片STM32F746NGH6、TFBGA216。
- 为保留板载LCD/SDRAM引脚，可先同意初始化板载默认外设，再按本文关闭不需要的外设。尤其关闭DCMI后再分配PC6/PC7给USART6。
- 新建独立目录，例如C:/New Folder/gptsdc_mx540；不要让5.4.0生成代码覆盖正在运行的旧项目，也不要只修改6.15.0 IOC的版本号。
- 本机已有STM32Cube FW_F7 V1.15.0，以及一个MxCube.Version=5.4.0、使用该包的旧工程。优先使用这一已知配套版本；确认Manage Embedded Software Packages中已安装。
- Project Manager：Toolchain=EWARM，匹配当前IAR 8.32；Keep User Code enabled。采用普通Flash工程。为便于后续迁移，可开启每个外设独立.c/.h，接回代码时按实际目录调整。

## 2. 需要的模块

|模块|配置与用途|
|---|---|
|SYS|Serial Wire调试；HAL Timebase=TIM6|
|RCC|HSE Crystal/Ceramic Resonator，25MHz|
|CORTEX_M7|I-cache开启，D-cache关闭；MPU沿用业务初始化函数|
|FMC|SDRAM Bank1、16位，板载8MiB SDRAM|
|LTDC|板载RGB接口、480×272，单图层RGB565|
|I2C3|PH7/PH8，FT5336触摸，轮询读取|
|USART6|PC6 TX、PC7 RX；115200、8N1、收发|
|CRC|启用，emWin初始化前开启CRC时钟|
|GRAPHICS / STemWin|STemWin，GUIBuilder启用，16位RGB565、单图层|
|FreeRTOS|CMSIS_V1，沿用一个显示业务任务|
|DMA2_Stream1|USART6_RX、Channel5、循环接收；接回驱动时统一初始化和中断归属|
|DMA2D|可启用以配合Graphics硬件配置；现有绘图适配不依赖其加速，Graphics加速先关闭|

显示端不用ADC采电位器/麦克风，也不用TIM1生成测试PWM。采样与PWM仍在发送板。ETH、USB Host、FATFS、SDMMC、DCMI、SAI、SPDIF、QUADSPI等当前基础显示业务不需要。

## 3. 时钟树：保持显示端200MHz

|参数|值|
|---|---|
|HSE|25MHz晶振，非Bypass|
|PLL Source|HSE|
|PLLM|25|
|PLLN|400|
|PLLP|2|
|PLLQ|9，沿用现值；它本身不是48MHz USB时钟|
|SYSCLK / HCLK|200MHz，AHB /1|
|APB1|/4 → 50MHz，APB1定时器100MHz|
|APB2|/2 → 100MHz，APB2定时器200MHz|
|电压/供电|Scale1、OverDrive，与当前工程一致|
|LTDC PLLSAIN|384|
|LTDC PLLSAIR|5|
|LTDC PLLSAI R后级分频|8|
|LCD像素时钟|9.6MHz = 25/25×384/5/8|

如要保留现有PLLSAI其它输出，可使用PLLSAIP=/8、PLLSAIQ=2；本轮不启用USB/SDMMC等消费者。不因默认示例是216MHz就把显示端改为216MHz，否则FMC时序、刷新计数和I2C Timing必须一起重新核算。发送端的216MHz无需改动，两板主频不必相同。

## 4. FMC / SDRAM

选择SDRAM1 Bank1，时钟使能SDCKE0、片选SDNE0、16位数据宽度、12位行地址和8位列地址，4个内部Bank。

|设置|值|
|---|---|
|Column address bits|8|
|Row address bits|12|
|Data width|16bit|
|Internal banks|4|
|CAS Latency|3|
|Write protection|Disabled|
|SDRAM clock|HCLK/2，即100MHz|
|Read burst|Enabled|
|Read pipe delay|0|
|Load to Active Delay / tMRD|2 cycles|
|Exit Self Refresh / tXSR|7 cycles|
|Self Refresh Time / tRAS|4 cycles|
|Row Cycle Delay / tRC|7 cycles|
|Write Recovery / tWR|3 cycles|
|Row Precharge / tRP|2 cycles|
|Row to Column / tRCD|2 cycles|

生成的HAL_SDRAM_Init只配置控制器。还要保留Scope_SdramStart中的开时钟、等待、预充电、自动刷新、模式寄存器加载及刷新计数0x0603；此计数与上面的100MHz配置配套。

板载SDRAM从0xC0000000开始。用Board Selector分配引脚后，重点确认SDNE0、SDCKE0而非Bank2引脚；其余地址/数据线沿用板载连接。

## 5. LTDC和屏幕控制

物理LCD接口沿用板载RGB888的24根颜色线；图层显存格式使用RGB565（16bit/像素）。这两处的位数描述不同，不要因此删掉板载RGB引脚。

|界面Timing参数|值|
|---|---|
|Horizontal Sync|41|
|Horizontal Back Porch|13|
|Active Width|480|
|Horizontal Front Porch|32|
|Vertical Sync|10|
|Vertical Back Porch|2|
|Active Height|272|
|Vertical Front Porch|2|
|HSYNC / VSYNC / DE polarity|Active Low|
|Pixel Clock polarity|IPC，与现有LTDC_PCPOLARITY_IPC一致|

生成代码中的HorizontalSync=40、VerticalSync=9是减1后的寄存器值，不应把40/9直接填入CubeMX的脉宽输入框。对应AccumulatedHBP=53、AccumulatedVBP=11、AccumulatedActiveW=533、AccumulatedActiveH=283、TotalWidth=565、TotalHeigh=285。

|图层0设置|值|
|---|---|
|图层数量|1|
|Window X0 / Y0|0 / 0|
|Window X1 / Y1|480 / 272|
|Image Width / Height|480 / 272|
|Pixel format|RGB565|
|Alpha / Alpha0|255 / 0|
|Blending factors|PAxCA / PAxCA|
|LTDC初始FB地址|0xC0000000|
|背景|黑色|

PI12=GPIO_Output，初始High，标签LCD_DISP；PK3=GPIO_Output，初始High，标签LCD_BL_CTRL。缺少这两路使能可能看不到图像。背光固定开，不设置为PWM。

LTDC global interrupt开启，抢占优先级5、子优先级0；现有垂直消隐换屏依赖这个中断。不能同时保留两个LTDC_IRQHandler实现。

## 6. I2C3触摸

|设置|值|
|---|---|
|SCL / SDA|PH7 / PH8，AF4开漏|
|Clock source|PCLK1=50MHz|
|速率|Standard Mode约100kHz|
|Timing寄存器|0x00C0EAFF，与当前硬件时钟配套|
|Addressing|7bit|
|Analog filter|Enabled|
|Digital filter|0|
|Dual address / General call|Disabled|

FT5336是外部从机，7位地址0x38，HAL发送地址0x70；不能把它填到STM32自身Own Address以代替访问地址。沿用当前Scope_TouchRead每20ms轮询，不要求触摸EXTI中断或I2C DMA。触摸坐标交换和按下/无触点/读取失败三态处理仍在代码里。

## 7. USART6与接收DMA

|设置|值|
|---|---|
|Mode|Asynchronous|
|TX / RX|PC6 / PC7，AF8|
|Baud|115200|
|Data / Parity / Stop|8bits / None / 1|
|Mode|TX and RX|
|Flow control|None|
|Oversampling|16|
|外设时钟|PCLK2=100MHz|

板间连线仍是本板PC6/D1 TX→对板PC7/D0 RX，两方向交叉并共地。USART6不是ST-LINK虚拟串口通道。

若在CubeMX登记接收DMA：USART6_RX → DMA2_Stream1 / Channel5，Peripheral-to-Memory，Circular，外设地址不递增、内存递增，外设和内存均Byte，Priority High、FIFO Disabled。DMA缓冲长度8192属于代码，不是此处的图形设置。

USART6 global IRQ和DMA2_Stream1 IRQ都开启，抢占优先级6、子优先级0。HT/TC/IDLE最终共同驱动循环接收。移植时统一CubeMX生成的DMA句柄与当前scope_port.c内部rx_dma，只保留一个初始化链和一份各中断向量，不直接叠加。

重要版本差异：已在本机FW_F7 V1.15.0的HAL源码中检查，未提供现代码使用的HAL_UARTEx_ReceiveToIdle_DMA和HAL_UARTEx_RxEventCallback接口。接回代码时要改为旧HAL可用的循环DMA+USART IDLE处理，并保留基于NDTR消费新字节的逻辑及恢复测试；不能只改IOC后直接复制现有scope_port.c就认为迁移完成。

## 8. CRC、FreeRTOS和STemWin

CRC使用默认设置，GUI_Init之前必须打开CRC外设时钟，现有Scope_GuiStart已经执行。CRC不是通信协议新增校验，不改变两板AA55协议。

FreeRTOS选择CMSIS_V1；defaultTask=Normal，Stack Size=4096，动态创建；configTOTAL_HEAP_SIZE=32768，configCHECK_FOR_STACK_OVERFLOW=2、malloc failed hook开启。已核对本机1.15.0 CMSIS适配：4096直接传给xTaskCreate，单位为32位栈元素，约16KiB。HAL毫秒时基选TIM6，SysTick供RTOS。

在5.4.0中找Middleware中的GRAPHICS图形配置，选择STemWin而非其它图形库，然后启用Use GUIBuilder。不同安装界面的树节点名称略有差别，以STemWin选项为准。

|图形参数|目标|
|---|---|
|图形库|STemWin / emWin|
|GUIBuilder|Enabled，工具版本V5.44|
|Display interface|LTDC|
|GUI layers|1|
|Color conversion|GUICC_M565|
|Frame buffer depth|16bit|
|SDRAM selection|SDRAM1_BANK1|
|GUI memory|512KiB；若GUI有KBytes输入框填512|
|DMA2D图形加速|先关闭，保持当前CPU绘图和后缓冲复制方式|

当前业务只有Scope_Run这一个任务调用GUI，GUI_OS=0；工程本身仍使用FreeRTOS。这里的0并非要求删除FreeRTOS。5.4.0若自动生成独立图形任务、GUI_X、LCDConf或HW_Init，后续要与当前单任务适配统一，不能让两套GUI或LTDC驱动同时运行。

本机工具可从STM32Cube_FW_F7_V1.15.0/Middlewares/ST/STemWin/Software/GUIBuilder.exe找到。导入交付包内GUIBuilder/ScopeDLG.c继续编辑；IAR只编译Core/Src中那一份。

## 9. 代码阶段要保持的内存布局

以下由链接配置和适配代码实现，不是要求每个地址都在CubeMX中找输入框。

|用途|地址/大小|
|---|---|
|LTDC前缓冲|0xC0000000，261120字节|
|LTDC后缓冲|0xC003FC00，261120字节|
|GUI独立RGB565画布|0xC0080000，261120字节|
|GUI heap|0xC0100000，512KiB|
|DMA接收专用段|.scope_dma在内部0x20040000，8192字节，32字节对齐|

不要沿用本机另一个旧例程的0x20010400显存地址，它不适合本项目的全屏双缓冲。DMA1/2不能使用DTCM作为接收缓冲，必须保留IAR ICF中的SRAM专用段。GUI画完独立画布，复制到后缓冲，仍由现有Scope_Present垂直消隐换屏。

## 10. 完成配置后应检查

- 新IOC头部显示MxCube.Version=5.4.0，固件包版本与所选一致。
- SYSCLK/HCLK=200MHz，LCD=9.6MHz，SDRAM=100MHz；未照搬其它旧示例的216MHz和10MHz LCD。
- PI12/PK3为高，LTDC/FMC脚位保留板载分配；PC6/PC7实际分配给USART6。
- LTDC为单图层RGB565，480×272，初始FB为0xC0000000。
- I2C3 PH7/PH8、USART6 1152008N1、接收DMA/中断优先级按本文设置。
- 已启用CRC、FreeRTOS CMSIS_V1和STemWin/GUIBuilder。
- 新工程路径独立，生成代码后尚需迁移GUI适配、串口IDLE兼容、中断归属、SDRAM上电流程、DMA链接段和业务任务。

现有tools/integrate.py主要针对旧6.15工程的生成格式，迁移到5.4时也要按新生成结构复核，不能不检查就运行并覆盖新工程。

## 参考依据

- 当前已实测显示工程：C:/New Folder/gptsdc_搭档协议适配版_20261009/gptsdc，main.c、scope_port.c、scope_emwin_port.c、GUIConf.h和FreeRTOSConfig.h。
- 本机5.4旧例程LTDCCCCC.ioc证明GRAPHICS、UseGUIBuilder、GUICC_M565与SDRAM1_BANK1等字段；该例程其它时序与地址不直接照搬。
- 本机STM32Cube_FW_F7_V1.15.0的HAL及CMSIS_RTOS源码，用于核查串口接口和任务栈单位。
- ST官方AN5426：https://www.st.com/resource/en/application_note/an5426-migrating-graphics-middleware-projects-from-stm32cubemx-540-to-stm32cubemx-550-stmicroelectronics.pdf ，说明5.5.0开始不再直接支持STemWin配置；5.4.0仍提供该图形中间件入口。
- ST官方LTDC例程说明：https://github.com/STMicroelectronics/STM32CubeF7/blob/master/Projects/STM32746G-Discovery/Examples/LTDC/LTDC_Display_1Layer/readme.txt ，包含41/13/480/32与10/2/272/2屏幕时序。
