> 历史记录：本文对应界面编辑前的底层准备阶段。当前两图界面、迁移和实测结果请看《迁移完成与联调说明.md》，不要按本文的空白窗口描述判断当前状态。

# 底层修改与GUI编辑准备说明

本次保留用户WindowDLG.c，未排版、未添加控件。已把旧版本依赖的底层适配到CubeMX5.4/FW_F7V1.15框架。

## 文件和调用关系

main.c设置MPU、启动GPIO→DMA→CRC→I2C3→USART6→图形硬件，在默认RTOS任务先初始化后台接收再GUI_Init。GUI_App.c创建用户窗口，随后轮询协议、触摸、GUI_Exec并osDelay(1)。只有此任务调用GUI。

|文件|作用|
|---|---|
|Core/Src/scope_uart_legacy.c|旧HAL循环DMA、IDLE/HT/TC、16KiB软件队列、NDTR去重与恢复；HAL_UART_Transmit只发一个命令字节。|
|Core/Src/scope_core.c|复用已验证AA55协议、50点解码、实际配置与期望配置分离、离线和设置等待、Vpp。|
|Core/Src/display_backend.c|串口字节→解析器→display_model，消费一次待发控制，向未来页面发布模型更新。|
|Core/Src/display_board.c|SDRAM MPU、I-cache开/D-cache关、SDRAM抽样自检和故障码。|
|Core/Src/display_touch.c|FT5336初始化重试、20ms触摸轮询、横屏坐标交换、读取错误保持按下状态。|
|STemWin/Target/GUIConf.c|512KiB GUI堆固定外部0xC0100000，不再申请512KiB片内数组。|
|STemWin/Target/HW_Init.c|保留原生5.4硬件初始化，SDRAM刷新改为1539。|
|STemWin/Target/STemwin_wrapper.c|保留5.4无DMA2D加速的单显存绘图框架，修正LineEvent回调名称、初始化成功返回和层尺寸。|
|STemWin/App/GUI_App.c|去掉Hello world内容，保持用户窗口与后台的唯一调度入口。|
|EWARM/stm32f746xx_flash.icf|普通RAM截至0x2003FFFF，.scope_dma位于0x20040000、8192字节。|
|tools/restore_display.py|重生成后的业务挂接恢复，不改用户布局。|

本版没有直接混入旧scope_emwin_port.c和旧双缓冲回调，避免与5.4框架重复。当前GUI仍按原生单显存绘制；用户新页面完成后再针对真实波形刷新验证和统一换屏策略。0xC0100000的GUI堆与0xC0000000显存不重叠。

## 页面后续绑定接口

包含display_backend.h，仅在GUI默认任务中调用：

- Display_GetModel()：读取const ScopeModel，frame.config.mask是发送端实际通道开关，timebase_us是实际10/5/1ms。
- frame.analog[0][i]、[1][i]：50点CH1/CH2毫伏数据；不要再次按ADC原码换算。
- frame.digital[i]：低3位对应D1/D2/D3，采样索引与模拟相同。
- Display_Action(1..5)：一次切换CH1、CH2、D1、D2、D3，映射A～E。
- Display_SelectTime(10000/5000/1000)：一次发送目标F/G/H，不循环模拟多个点击。
- Display_Action(7)：一次发送I。当前协议没有频率回读，页面不能把本地点击次数当作确认频率。
- 可在独立页面绑定文件中提供强定义Display_OnModel(const ScopeModel *,uint32_t)，更新GRAPH和状态文本；默认弱钩子不画任何内容。

配置等待、离线时API拒绝新操作。控件事件与程序回填要在后续绑定层抑制重入；按住不连发PWM，复选框更新不应再次发送A～E。现阶段没有这些控件，因此没有宣称新版按钮已经手指实测。

## 诊断变量

- display_stage=3：后台已启动且用户根窗口创建成功。
- display_fault=0：未触发硬件/内存故障；0x101 SDRAM检查、0x202接收启动、0x301 GUI初始化、0x302窗口创建、0x501栈、0x502堆、0x900 HAL失败。
- scope_uart_errors：串口或接收队列错误；自动恢复不会抹掉累计记录。
- display_touch_ready：触摸配置就绪；display_touch_init_failures记录上电配置暂未应答的次数，display_touch_errors记录就绪后的读取错误，两个计数不同。
- display_model.received/rejected：有效接收/拒绝帧数；known表示最近实际配置可信。

## 本次验证结果

- 工作副本IAR构建0错误0警告。6个主机C测试通过，另有恢复工具完整回归。
- 实机实际SystemCoreClock=200000000，display_stage=3，GUI在外部堆正常初始化。
- 10、5、1ms三档分别验证五路逐项关到全关、再逐项开到全开，返回帧配置正确。
- 正常运行约15秒，记录新增267帧，触摸轮询计数持续增加，串口错误、拒绝帧和触摸读取错误均为0。
- 原Flash先完整备份1MiB，新底层短暂下载验证完成后，已恢复测试前Flash并校验成功；发送端mask和时基恢复到测试前状态，PWM未修改。

实机控制检查通过调试器向模型排队一次事件，实际后台调用旧HAL发送并由发送端返回配置；不是对不存在的新页面控件做假点击。少数调试写入因目标立刻消费状态，工具回读会变化；验证只读取实际反馈，不重复发送切换命令。

## 当前边界

真实数据已经进入后台，但新窗口仍是用户原稿，尚未放置GRAPH/按钮并绑定数据，所以不会自动显示新波形页面。下一步由用户编辑根窗口和控件，再逐步连接这些接口与完成新页面实测。
