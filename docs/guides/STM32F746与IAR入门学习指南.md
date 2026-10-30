# STM32F746 开发板与 IAR 入门学习指南

这份指南按你的 STM32F746G-DISCO、IAR 和断网编程考试准备。学习目标：认识开发板，能用 CubeMX 建立最小工程，在 IAR 写代码、编译、烧录、调试，最后独立完成 GPIO、外部中断与定时器综合题。

建议一边操作一边阅读，每次只增加一个功能。入门练习建立独立工程，保留已有课程设计成果。

## 一、先认识你手上的板子

### 1. 芯片、开发板和程序有什么区别

- **STM32F746NGH6**：主控芯片，执行你的机器指令，内部有 CPU、Flash、RAM 和各种外设。
- **STM32F746G-DISCO**：开发板，把主控芯片与供电、下载器、屏幕、按钮、存储器等接在一起。
- **程序**：你写的 C 代码经过编译、链接后写入芯片的 Flash；正常复位后，芯片从启动流程进入 `main()`。
- **HAL**：ST 提供的外设驱动函数。例如调用 `HAL_GPIO_WritePin()` 可以设置 GPIO 输出电平。
- **CubeMX**：选择引脚、时钟和外设，生成初始化代码。
- **IAR Embedded Workbench for Arm**：编辑、编译、链接、下载与调试软件。

不要把“板子亮灯”“程序下载成功”“程序功能正确”混为一件事。供电灯亮只说明相关供电存在。

### 2. 第一阶段认识这些部件就够了

| 部件 | 用途 | 初学时怎么用 |
|---|---|---|
| STM32 主控 | 执行程序 | 通过 IAR 下载自己的程序 |
| ST-LINK | 下载和调试工具 | 已集成在板上，无需再接另一只下载器 |
| CN14，ST-LINK USB口 | 连接电脑、下载调试，按跳线配置可供电 | 认准板上ST-LINK标记 |
| B2，RESET | 复位主控 | 程序从启动流程重新开始 |
| B1，USER | 用户输入 | GPIO、EXTI练习 |
| LD1，用户LED | 可编程指示灯 | 第一个GPIO练习 |
| Arduino排针 | 引出芯片引脚 | 接扩展模块或定时器回环线 |
| LCD、触摸与SDRAM | 显示端使用 | GPIO入门练习暂不需要初始化它们 |

常见 F746G-DISCO 板卡用户 LED LD1 接 **PI1**，高电平亮；USER 按钮接 **PI11**，按下为高电平。先对照你的板卡型号、丝印和原理图；若板子经过改装或有外接模块，以实际连接为准。

根据你现有的引脚对应资料：

| 排针名称 | STM32引脚 | 可用功能举例 |
|---|---|---|
| D13 | PI1 | GPIO、SPI2_SCK；与用户LED共用相关引脚 |
| D10 | PA8 | TIM1_CH1 |
| D9 | PA15 | TIM2_CH1 |
| D3 | PB4 | TIM3_CH1 |
| D1 | PC6 | USART6_TX、TIM3_CH1 |
| D0 | PC7 | USART6_RX、TIM3_CH2 |

**D1不是GPIO第1号引脚，PC6也不是排针第6脚。** D1是排针标签，PC6表示GPIOC的第6位。一个引脚同时只能按配置承担相应功能，不能一边当串口TX，一边当定时器输出。

### 3. 接电脑前做什么

1. 检查板卡丝印与接口，先移除不需要的扩展模块和短接线。
2. 使用能够传数据的USB线，连接CN14板载ST-LINK口。
3. 核对供电跳线。使用ST-LINK USB供电时，按本板说明选择JP1的 `5V link` 位置；不要仅凭跳线朝向猜测。
4. 在Windows设备管理器中确认识别到ST-LINK相关设备。未识别时依次检查USB线、接口、供电和驱动。
5. 入门时用这一种供电方式即可。GPIO按3.3V逻辑使用；改线时断电，勿将5V电源误接到信号引脚。

## 二、理解一次开发的完整流程

```text
题目要求
  → 选择外设和引脚
  → CubeMX配置并生成初始化代码
  → IAR编写功能代码
  → 编译和链接
  → ST-LINK写入Flash
  → 运行程序
  → 断点/变量/实物现象验证
```

### 常见文件分别是什么

| 文件或目录 | 含义 |
|---|---|
| `.ioc` | CubeMX配置：引脚、外设、时钟 |
| `EWARM/Project.eww` | IAR工作空间，一般从它打开工程 |
| `.ewp` | IAR编译工程：文件列表、宏、选项 |
| `.ewd` | IAR调试配置 |
| `Core/Src/main.c` | 初始化与主程序入口 |
| `Core/Inc/main.h` | 主程序声明、引脚标签等 |
| `stm32f7xx_it.c` | 中断入口，通常调用HAL中断处理函数 |
| `stm32f7xx_hal_msp.c` | 外设底层时钟、GPIO复用等配置 |
| `Drivers` | HAL和CMSIS驱动 |
| `.icf` | IAR链接配置，安排Flash/RAM区域 |
| `.out` | 可执行目标文件，包含调试信息 |
| `.hex` | 可用于烧录的十六进制文件；IAR调试通常使用.out |

打开 `.ioc` 是配置硬件；打开 `.eww` 是进入IAR工程。编辑源文件不会自动更新芯片，修改后必须重新编译、下载。

## 三、建立第一个独立练习工程

练习名称可以叫 `LED_Practice`，建议保存在 `C:\New Folder\ceju\practice\LED_Practice`。不覆盖 `gptsdc` 或 `partner-uart`。

### CubeMX配置步骤

1. 新建项目，按实际芯片选择STM32F746NGH6。使用芯片选择方式可避免板级默认启用大量外设；如果从板卡模板开始，也要检查默认外设。
2. 在 `SYS` 中将Debug设为 **Serial Wire**，保留SWD调试接口。
3. 将 **PI1** 配置为 `GPIO_Output`，设置推挽输出、无上下拉、低速，初始输出低电平。关闭占用PI1的其他外设功能。
4. 将PI1的用户标签设为 **LED**，生成后应出现 `LED_Pin`、`LED_GPIO_Port`。
5. 此时只练LED，USER按钮可暂不配置。下一题再将PI11配置为GPIO输入。
6. 时钟先保持工具生成的有效基础配置即可；LED练习不需要强行设置200MHz。定时器练习时再专门核对时钟树。
7. Project Manager中填写项目名与目录，Toolchain/IDE选择 **EWARM**。如果界面要求版本，选择与已安装IAR兼容的选项。
8. 在Code Generator选项中启用保留用户代码的选项，例如 `Keep User Code when re-generating`；具体名称随CubeMX版本略有不同。
9. 点击Generate Code。若提示需要芯片固件包，应在考试前安装或导入匹配版本，确保断网时也能生成。

HAL函数库不是你每道题都要自己重写的内容。CubeMX负责初始化，你负责题目功能、状态与算法。

## 四、在IAR里打开和编写代码

### 1. 打开工程和认识界面

1. 启动 **IAR Embedded Workbench for Arm**。
2. `File → Open → Workspace`，打开练习工程 `EWARM/Project.eww`。
3. 左侧Workspace中找到 `main.c`，双击打开。
4. 工程配置初学时选择带调试信息的配置，通常是Debug；名称以实际工程为准。

| 区域 | 用途 |
|---|---|
| Workspace | 找工程、分组与源文件 |
| 代码编辑区 | 编写和修改源文件 |
| Build/Messages | 查看编译错误和警告 |
| Watch | 调试时观察变量 |
| Call Stack | 查看程序经哪些函数走到当前位置 |

### 2. 自己的代码写在哪里

CubeMX生成的文件有这样的标记：

```c
/* USER CODE BEGIN 2 */
/* 这里放初始化后的自定义启动代码 */
/* USER CODE END 2 */
```

重新生成时，自定义内容应放在相应的BEGIN与END之间。不要删除标记，也不要把第二个 `main()` 粘贴到已有 `main.c` 中。

常见位置：

| 区域 | 常见用途 |
|---|---|
| Includes | 自己的头文件 |
| PV | 全局变量 |
| PFP | 函数声明 |
| USER CODE 2 | 外设初始化完成后的启动，如启动定时器 |
| while(1)内的用户区域，常为USER CODE 3 | 持续运行的功能逻辑 |
| USER CODE 4 | 自定义函数与HAL回调 |

若自己创建 `app.c`，还要在IAR工程分组中通过Add Files加入编译。文件出现在文件夹里，并不自动意味着IAR会编译它。

## 五、第一题：LED每500ms翻转一次

前提：PI1已配置为输出，标签LED，`MX_GPIO_Init()`已经执行。本例为无FreeRTOS的最小练习工程；不直接粘贴到显示端工程的main循环里。

### 写入代码

在 `USER CODE BEGIN PV` 中放入一个调试用全局变量：

```c
/* 便于在Watch观察翻转次数。volatile不等于线程安全。 */
volatile uint32_t led_toggle_count = 0;
```

在 `USER CODE BEGIN 2` 中放入：

```c
/* 从GPIO初始化完成之后开始计时 */
uint32_t last_toggle = HAL_GetTick();
```

在已有 `while (1)` 内的用户代码区域放入：

```c
uint32_t now = HAL_GetTick();

if ((uint32_t)(now - last_toggle) >= 500U)
{
    last_toggle = now;
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    led_toggle_count++;
}
```

理解：默认HAL时基下 `HAL_GetTick()` 返回毫秒计数；经过500ms翻转一次；未到时间时继续运行主循环。无符号时间差允许在计数回绕附近正常判断短时间间隔。

**翻转间隔500ms，完整亮灭周期1秒，闪烁频率1Hz。** 2Hz完整闪烁应每250ms翻转一次。

先完成500ms，再改为100ms，验证“改代码、编译、下载、观察”的完整流程。

## 六、编译：把C代码变成可下载的程序

### 操作

1. 保存文件。
2. 第一次执行 `Project → Rebuild All`。
3. 查看Build窗口，检查Error和Warning。后续小改动可用 `Project → Make`。

编译器将源文件转换为目标代码；链接器把目标代码、库与内存配置组合为可执行程序。编译成功不代表引脚和功能一定正确。

### 常见错误怎么处理

| 提示或现象 | 首先检查 |
|---|---|
| 某变量未定义 | 拼写、声明位置、作用域、大小写 |
| 找不到头文件 | 文件是否存在，头文件搜索路径是否包含对应目录 |
| 函数未定义的链接错误 | 实现文件是否加入工程，名称是否一致 |
| main或回调重复定义 | 是否粘贴了两个实现 |
| 少分号或括号 | 从第一条错误往上检查，不只看光标所在行 |
| 内存区域不足 | 结合链接map检查；不要随意扩大芯片Flash/RAM范围 |

**先修第一条错误，重新编译。** 后面的很多错误可能是它引起的连锁反应。

## 七、烧录并运行

### 检查IAR选项

右键工程 → Options：

- `General Options → Target`：芯片应与实际STM32F746NG匹配。
- `Debugger → Setup`：Driver选择 **ST-LINK**。
- ST-LINK相关设置：接口选择 **SWD**；速度保持兼容设置，遇到连接问题再尝试降低。
- Flash下载设置：检查已启用合适的Flash loader；CubeMX生成的正确工程一般已有相关配置。

具体选项名称随IAR版本略有区别。不要把“调试器驱动”“芯片型号”“GPIO引脚”当成同一个设置。

### 下载步骤

1. 板子通过CN14连接电脑并供电。
2. 确认选中了正确的练习工程和配置，编译无错误。
3. 执行 `Project → Download and Debug`。
4. IAR下载程序后可能停在 `main()` 附近。
5. 执行 `Debug → Go`，让程序继续运行。此时LED才应开始翻转。

“Download and Debug”是将程序写入并进入调试；“Go”是继续执行。停在main时，后面的外设初始化可能还没有运行。

完成后退出调试，保留供电并按RESET，检查程序能否重新独立运行。断开USB如果同时失去供电，板子当然不会继续运行。

### 三种按钮要分清

| 操作 | 含义 |
|---|---|
| 实物B2 RESET | 主控复位，重新启动已有Flash程序 |
| IAR复位/Reset | 调试器控制目标复位或重启，具体行为取决于调试设置 |
| Download and Debug | 下载所选工程构建结果，再启动调试 |

按RESET不会把刚改但未下载的源代码写入芯片。

## 八、调试：学会看程序为什么没反应

### 1. 断点

在 `HAL_GPIO_TogglePin()` 所在可执行代码行设置断点，点击Go。执行到这里时暂停，说明计时条件确实成立。

观察之后要再次Go。程序停在断点时不继续闪烁；不要拿暂停状态判断正常运行周期。

### 2. Watch观察变量

通过View中的Watch窗口添加 `led_toggle_count`。每次经过翻转语句计数增加。

局部变量 `now`、`last_toggle` 通常需在main对应作用域暂停时观察；编译优化可能让某些变量无法显示。入门练习降低编译器优化并保留调试信息，重新编译下载。

可观察的内容还包括：按键事件计数、当前模式、目标闪烁间隔、捕获值和测得频率。

### 3. 单步

- **Step Over**：执行当前语句，通常不进入被调用函数。
- **Step Into**：可能进入被调用函数，适合查看函数内部。
- **Step Out**：运行到当前函数返回调用者。
- **Go**：继续运行到下一断点或主动暂停。

第一次先用Step Over理解自己的逻辑。若单步进入HAL内部不知道在哪里，查看Call Stack，再用Step Out返回。

### 4. 中断为什么没有进入

按以下通路逐项检查：

```text
外设/引脚配置
 → 外设产生事件并允许中断
 → NVIC允许相应IRQ
 → 对应IRQHandler运行
 → HAL中断处理函数
 → 你的HAL回调
```

例如定时器：配置完成之后，还需要 `HAL_TIM_Base_Start_IT(&htimx)`。EXTI则要核对引脚、边沿和共享IRQ；PI11对应EXTI11，通常归入EXTI15_10这个共享中断入口。

在你的回调中区分定时器实例或引脚来源。中断中只做短处理，不写长时间等待；由中断与主循环共享的标志通常应声明volatile，但复杂共享操作还需考虑一致性。

## 九、第二题：用USER按钮控制LED

将PI11配置为GPIO输入并生成代码。按实际板卡电路设置上下拉；标准USER按钮有板级电路，不能套用“所有按键都上拉且按下为低”的结论。

在while(1)用户区域中，先单独练习：

```c
/* 标准板卡USER按下为高电平：按下亮，松开灭。 */
GPIO_PinState pressed = HAL_GPIO_ReadPin(GPIOI, GPIO_PIN_11);
HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, pressed);
```

这题与上一题分别运行，避免两个逻辑同时写LED引脚导致观察混乱。先用Watch或断点确认实际按键电平，再进入EXTI和消抖题。

## 十、面向考试的训练顺序

| 顺序 | 练习 | 合格标准 |
|---|---|---|
| 1 | GPIO让LED闪烁 | 不看完整答案能配置、写入、编译、下载 |
| 2 | GPIO读取USER按钮 | 能解释按下与松开的电平 |
| 3 | USER按键EXTI，每按一次切换LED | 正确边沿和IRQ，消抖后一次按压只触发一次功能 |
| 4 | 定时器1ms更新中断，累计500ms翻转LED | 会算PSC/ARR，正确启动_IT并写回调 |
| 5 | EXTI切换200/500/1000ms翻转间隔 | 按键和计时同时工作，不用中断内长延时 |
| 6 | 输出比较产生100/500/1000Hz方波 | 会用CCR，知道一次翻转是半个周期 |
| 7 | 输入捕获测量方波频率 | 两次同类边沿算周期，处理计数回绕 |
| 8 | 测高电平脉宽和占空比 | 分清上升/下降沿、周期与脉宽，处理无信号 |
| 9 | 综合：按键调频、输出比较、输入捕获、LED运行指示 | 断网限时独立完成，保留实测结果 |

普通向上计数的定时器：

```text
计数频率 = 定时器输入时钟 / (PSC + 1)
更新周期 = (PSC + 1) × (ARR + 1) / 定时器输入时钟
信号频率 = 计数频率 / 相邻同类边沿间的计数差
```

时钟树中的定时器输入时钟不一定等于CPU主频或APB总线时钟，先查具体TIM的时钟来源与分频设置。使用计数差时考虑ARR回绕，跨多个回绕还需要溢出计数。

## 十一、遇到问题先按这张表排查

| 现象 | 排查顺序 |
|---|---|
| 找不到ST-LINK | CN14接口、数据线、供电、设备管理器、驱动 |
| 找到ST-LINK但连不上芯片 | SWD配置、芯片供电、复位、接口速度、引脚占用 |
| 下载成功但LED没动 | 是否Go、是否停在断点、main是否继续执行、引脚和GPIO模式 |
| 修改后还是旧效果 | 是否编译下载了正确工程与配置，是否打开了另一个副本 |
| LED闪得不对 | 翻转间隔与完整周期混淆，时基、定时器时钟和PSC/ARR |
| 一次按键多次触发 | 机械抖动、边沿选择、是否在主循环按电平反复切换 |
| 回调没进入 | 外设启动、事件使能、NVIC、IRQHandler与HAL调用 |
| Watch变量不可见 | 作用域、是否暂停、调试信息、编译优化 |
| 停在Error_Handler/HardFault | 暂停查看Call Stack及出错位置，不反复下载猜原因 |

遇到错误时保存第一条编译错误、调用栈或实际现象，再做一次明确修改。每次同时改很多地方，会难以判断是哪一步有效。

## 十二、你的现有项目如何打开

| 工程 | 工作空间 | 用途 |
|---|---|---|
| 原显示端基础版 | `C:\New Folder\gptsdc\EWARM\Project.eww` | 保留的旧协议版本，配置gptsdc |
| 搭档AA55对接版 | `C:\New Folder\ceju\display-work\partner-uart\EWARM\Project.eww` | 配置partner_uart，两板对接 |
| 同一副本的串口自测 | 上面同一个工作空间 | 配置partner_uart_selftest，只做本板TX/RX回环 |

这两个协议版本不能混着连接。新版回环必须明确显示UART SELFTEST，并按其教程操作；DEMO本身不能验证串口。修改测试程序会覆盖当前芯片Flash中的程序，但磁盘工程保留后可以重新编译下载显示端程序。

## 十三、考前做一次真正的断网演练

1. 确认IAR可正常启动、许可可用，ST-LINK可识别。
2. 保存芯片软件包、资料和练习工程。官方包的依赖要完整，不能只保存main.c。
3. 断开网络，用CubeMX生成一个工程，检查不需要再下载软件包。
4. IAR打开、编译、下载，并确认复位后能运行。
5. 从空白功能开始限时做一道综合题；记录卡在配置、计算、代码还是调试。
6. 保存一页自己的速查：引脚、PSC/ARR公式、启动函数、四种回调、下载步骤。

## 参考资料

- 本文件夹的[开发板说明与电路图](<C:/New Folder/ceju/开发板说明及电路图(1).pdf>)、[排针与芯片引脚对应图](<C:/New Folder/ceju/引脚对应图STM32746G(1).pdf>)。
- [IAR官方工程创建与编译入门](https://updates.iar.com/FileStore/STANDARD/001/001/665/arm/doc/infocenter/GettingStarted/CreatingAnApplicationProject/CreatingAnApplProj.ENU.html)：用于核对工作空间、源文件、构建和调试流程。
- [ST STM32F7 HAL手册 UM1905](https://www.st.com/resource/en/user_manual/um1905-description-of-stm32f7-hal-and-lowlayer-drivers-stmicroelectronics.pdf)：查GPIO、NVIC及定时器接口。
- [ST定时器应用笔记 AN4776](https://www.st.com/resource/en/application_note/an4776-generalpurpose-timer-cookbook-for-stm32-microcontrollers-stmicroelectronics.pdf)：理解时间基准、输出比较和输入捕获。
- [ST STM32F7官方例程目录 AN4731](https://www.st.com/resource/en/application_note/an4731-stm32cube-mcu-package-examples-for-stm32f7-series-stmicroelectronics.pdf)：查找对应功能参考，不同板卡例程需核对引脚。

本指南中的LED和按键片段是教学代码，需按上述配置写入新生成工程；本轮未生成、编译或上板验证该练习工程。现有显示端的构建记录不能代替这些练习的实物结果。
