"""CubeMX5.4重新生成后恢复底层挂接；不写入用户WindowDLG.c布局。"""

from pathlib import Path
import re, xml.etree.ElementTree as ET

P = Path(__file__).resolve().parents[1]


def read(rel):
    # CubeMX5.4可能按中文Windows默认编码生成；业务恢复后统一写UTF-8 BOM供IAR读取。
    data = (P / rel).read_bytes()
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("gb18030")
    # 保持原read_text的通用换行语义，重复执行不累积回车。
    return text.replace("\r\n", "\n").replace("\r", "\n")


def write(rel, s):
    (P / rel).write_text(
        s, encoding="utf-8-sig" if Path(rel).suffix in (".c", ".h", ".icf") else "utf-8"
    )


def section(s, name, body):
    pattern = (
        r"(/\* USER CODE BEGIN "
        + re.escape(name)
        + r" \*/).*?(/\* USER CODE END "
        + re.escape(name)
        + r" \*/)"
    )
    s, n = re.subn(pattern, lambda m: m[1] + "\n" + body + "\n  " + m[2], s, flags=re.S)
    if n != 1:
        raise RuntimeError("找不到唯一USER区：" + name)
    return s


# 先验证原生时钟输出，防止6.15遗留的隐式PLL源在5.4中被解释成HSI。
s = read("Core/Src/main.c")
if not all(
    value in s
    for value in [
        "RCC_PLLSOURCE_HSE",
        "PLLN = 400",
        "PLLM = 25",
        "RCC_PLLP_DIV2",
        "PWR_REGULATOR_VOLTAGE_SCALE1",
    ]
):
    raise RuntimeError("请先在5.4配置HSE25MHz、PLL25/400/2、200MHz后重新生成")
s = section(
    s,
    "Includes",
    '/* 底层入口，与用户窗口布局解耦。 */\n#include "display_board.h"\n#include "display_backend.h"',
)
s = section(
    s, "SysInit", "  /* FMC访问外部SDRAM前设置MPU与缓存策略。 */\n  Display_BoardPrepare();"
)
# 图形硬件仍由原生5.4 HW_Init负责；GUI_Init移到调度器启动后的唯一GUI任务。
s = re.sub(r"^\s*GRAPHICS_(?:HW_Init|Init)\(\);[^\n]*", "", s, flags=re.M)
s = section(
    s,
    "2",
    "  /* 本次GUI堆在SDRAM，必须完成上电与检查后才能GUI_Init。 */\n  GRAPHICS_HW_Init();\n  if(!Display_SdramCheck())Display_Fatal(0x101);",
)
# 参数星号两侧的空格可由编辑器调整；恢复时同时兼容 CubeMX 原生格式和整理后的格式。
pattern = r"void StartDefaultTask\(void const\s*\*\s*argument\)\s*\{.*?\n\}"
body = """void StartDefaultTask(void const *argument)
{
    /* OS版emWin使用RTOS同步对象，调度器启动后仅此任务初始化及调用GUI。 */
    (void)argument;

    /* 先启动接收再初始化图形，避免GUI初始化期间发送板持续发包而串口尚无接收缓冲。 */
    if (!Display_BackendInit())
        Display_Fatal(0x202);

    GRAPHICS_Init();
    GRAPHICS_MainTask();

    /* USER CODE BEGIN 5 */
    /* 图形主任务正常不返回，意外返回视为故障。 */
    Display_Fatal(0x204);
    /* USER CODE END 5 */
}"""
s, n = re.subn(pattern, lambda m: body, s, flags=re.S)
if n != 1:
    raise RuntimeError("找不到默认任务定义")
s = section(
    s,
    "Error_Handler_Debug",
    "  /* HAL失败后停止，避免继续访问未初始化的外部显存。 */\n  Display_Fatal(0x900);",
)
# 先开DMA2时钟再HAL_UART_Init，后者的MSP会初始化DMA流。
pos = s.index("  /* Initialize all configured peripherals */")
end = s.index("  /* USER CODE BEGIN 2 */", pos)
calls = re.findall(r"\b(MX_\w+_Init)\(\);", s[pos:end])
calls = ["MX_GPIO_Init", "MX_DMA_Init"] + [
    name for name in calls if name not in ("MX_GPIO_Init", "MX_DMA_Init")
]
init = "  /* Initialize all configured peripherals */\n  /* DMA2时钟先于USART6的MSP初始化，重复恢复保持相同顺序。 */\n"
init += "".join("  " + name + "();\n" for name in calls)
s = s[:pos] + init + s[end:]
s = re.sub(
    r"HAL_NVIC_SetPriority\(DMA2_Stream1_IRQn, \d+, 0\);[^\n]*",
    "HAL_NVIC_SetPriority(DMA2_Stream1_IRQn, 6, 0); /* 与USART6同级，接收游标不重入。 */",
    s,
)
# USB FS来自PLLSAIP=384MHz/8=48MHz，主PLL的400/9不满足USB。
s = s.replace(
    "RCC_PERIPHCLK_LTDC|RCC_PERIPHCLK_USART6",
    "RCC_PERIPHCLK_LTDC|RCC_PERIPHCLK_CLK48|RCC_PERIPHCLK_USART6",
)
if "PeriphClkInitStruct.Clk48ClockSelection =" not in s:
    s = s.replace(
        "  PeriphClkInitStruct.Usart6ClockSelection =",
        "  /* 与LCD共用PLLSAI，USB固定48MHz且不改变LCD的9.6MHz。 */\n  PeriphClkInitStruct.Clk48ClockSelection = RCC_CLK48SOURCE_PLLSAIP;\n  PeriphClkInitStruct.Usart6ClockSelection =",
    )
# SDMMC1与USB共享正确48MHz源，SD端口在GUI启动后只读识卡。
if "RCC_PERIPHCLK_SDMMC1|" not in s:
    s = s.replace(
        "PeriphClkInitStruct.PeriphClockSelection = ",
        "PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_SDMMC1|",
    )
if "PeriphClkInitStruct.Sdmmc1ClockSelection =" not in s:
    s = s.replace(
        "  PeriphClkInitStruct.Usart6ClockSelection =",
        "  /* SDMMC1采用CLK48，不改变CPU、LCD和UART时钟。 */\n  PeriphClkInitStruct.Sdmmc1ClockSelection = RCC_SDMMC1CLKSOURCE_CLK48;\n  PeriphClkInitStruct.Usart6ClockSelection =",
    )
write("Core/Src/main.c", s)
# CubeMX基础配置不启用USB中间件；独立原生Device端口由恢复工具链接，避免生成器覆盖。
s = read("Core/Inc/stm32f7xx_hal_conf.h")
s = s.replace(
    "/* #define HAL_PCD_MODULE_ENABLED   */",
    "#define HAL_PCD_MODULE_ENABLED /* CN13只读MSC设备。 */",
)
s = s.replace(
    "/* #define HAL_SD_MODULE_ENABLED   */", "#define HAL_SD_MODULE_ENABLED /* 板载CN3 SDMMC。 */"
)
write("Core/Inc/stm32f7xx_hal_conf.h", s)
# 使用独立且已测的FatFs配置，禁用自动格式化及多任务共享。
(P / "FATFS/Target").mkdir(parents=True, exist_ok=True)
(P / "FATFS/Target/ffconf.h").write_bytes((P / "tools/sd_ffconf.h").read_bytes())

s = read("Core/Src/stm32f7xx_hal_msp.c")
s = re.sub(
    r"(?m)^\s*hdma_usart6_rx.Init.Priority = DMA_PRIORITY_\w+;.*$",
    "    hdma_usart6_rx.Init.Priority = DMA_PRIORITY_HIGH; /* 保证连续接收搬运优先级。 */",
    s,
)
s = re.sub(
    r"HAL_NVIC_SetPriority\(USART6_IRQn, \d+, 0\);[^\n]*",
    "HAL_NVIC_SetPriority(USART6_IRQn, 6, 0); /* 与接收DMA同级，避免回调相互抢占。 */",
    s,
)
write("Core/Src/stm32f7xx_hal_msp.c", s)
s = read("Core/Src/stm32f7xx_it.c")
s = section(
    s,
    "Includes",
    '/* 旧HAL空闲中断适配，保留CubeMX生成的唯一向量。 */\n#include "scope_uart_legacy.h"',
)
s = section(
    s,
    "USART6_IRQn 0",
    "  /* 清除IDLE并按实际NDTR收新字节，再交HAL处理错误。 */\n  ScopeUart_IdleIRQ();",
)
write("Core/Src/stm32f7xx_it.c", s)

s = read("STemWin/Target/GUIConf.c")
s = re.sub(
    r"#define GUI_NUMBYTES[^\n]*",
    "#define GUI_NUMBYTES (512u * 1024u) /* 512KiB，实际来自外部SDRAM。 */",
    s,
)
s = re.sub(
    r"(?m)^static U32 extMem\[[^\n]*;",
    "/* 不用内部静态数组；外部GUI堆与显存分开，避免片内RAM溢出。 */",
    s,
)
s = re.sub(
    r"GUI_ALLOC_AssignMemory\([^;]+;",
    "GUI_ALLOC_AssignMemory((void *)0xC0100000u, GUI_NUMBYTES);",
    s,
)
write("STemWin/Target/GUIConf.c", s)
s = read("STemWin/Target/HW_Init.c")
s = re.sub(
    r"#define REFRESH_COUNT[^\n]*",
    "#define REFRESH_COUNT 0x0603u /* 100MHz SDRAM时钟的已实测刷新计数1539。 */",
    s,
)
write("STemWin/Target/HW_Init.c", s)
s = read("STemWin/Target/STemwin_wrapper.c")
if '#include "display_board.h"' not in s:
    s = s.replace(
        '#include "STemwin_wrapper.h"',
        '#include "STemwin_wrapper.h"\n/* 图形初始化失败进入统一故障入口。 */\n#include "display_board.h"',
    )
s = s.replace(
    "void HAL_LTDC_LineEvenCallback(",
    "/* 修正模板回调拼写，与HAL真实LineEvent接口对应。 */\nvoid HAL_LTDC_LineEventCallback(",
)
if "case LCD_X_INITCONTROLLER:" not in s:
    s = s.replace(
        "  switch (Cmd) \n  {",
        "  switch (Cmd) \n  {\n  /* FMC/LTDC已由GRAPHICS_HW_Init完成，不重复重置硬件。 */\n  case LCD_X_INITCONTROLLER:\n    break;",
    )
if "layer_prop[i].xSize = XSIZE_PHYS;" not in s:
    s = s.replace(
        "    layer_prop[i].pending_buffer = -1;",
        "    /* 记录真实尺寸供后续缓冲地址计算，避免依赖尚未收到的SETSIZE命令。 */\n    layer_prop[i].xSize = XSIZE_PHYS;\n    layer_prop[i].ySize = YSIZE_PHYS;\n    layer_prop[i].pending_buffer = -1;",
    )
s = re.sub(
    r"^\s*GUI_Init\(\);[^\n]*",
    "  /* GUI初始化在唯一RTOS任务中执行；失败不能继续创建窗口。 */\n  if(GUI_Init()!=0)Display_Fatal(0x301);",
    s,
    flags=re.M,
)
# 使用5.4原生多缓冲路径，两个RGB565显存共522240字节，不与0xC0100000 GUI堆重叠。
s = re.sub(
    r"#define NUM_BUFFERS[^\n]*", "#define NUM_BUFFERS 2 /* 原生emWin双缓冲，空白期统一换屏。 */", s
)
if "volatile uint32_t display_presented_frames;" not in s:
    s = s.replace(
        "extern LTDC_HandleTypeDef    hltdc;",
        "extern LTDC_HandleTypeDef    hltdc;\n/* 记录LTDC真实完成的换屏次数，便于观察刷新是否持续。 */\nvolatile uint32_t display_presented_frames;",
    )
if "display_presented_frames++;" not in s:
    s = s.replace(
        "      /* Clear pending buffer flag of layer */",
        "      /* 仅在真实切换显存后增加刷新诊断计数。 */\n      display_presented_frames++;\n      /* Clear pending buffer flag of layer */",
    )
s = s.replace(
    "  case LCD_X_INITCONTROLLER:\n    break;",
    "  case LCD_X_INITCONTROLLER:\n    /* 启动第一条行事件，后续回调负责续约；不启动则双缓冲永远等不到确认。 */\n    if(HAL_LTDC_ProgramLineEvent(&hltdc,0)!=HAL_OK)r=-1;\n    break;",
)
s = s.replace(
    "// WM_MULTIBUF_Enable(1);",
    "WM_MULTIBUF_Enable(1); /* 所有窗口共同使用原生双缓冲，不混用旧画布呈现器。 */",
)
# 只有原生换屏队列已清空才能捕获前台；不混用独立绘制/交换路径。
if "int Display_FrameReady(void)" not in s:
    s += "\n/* 导出截图等待原生缓冲交换完成，避免图像与冻结帧不一致。 */\nint Display_FrameReady(void){return layer_prop[0].pending_buffer<0;}\n"
write("STemWin/Target/STemwin_wrapper.c", s)
# 厂商OS适配误用mutex API释放semaphore，修正后事件才能真正唤醒。
# 同版本USB core存在错误吞没和未配置清理缺陷，重生成/替换中间件后也应恢复。
usb_core = "Middlewares/ST/STM32_USB_Device_Library/Core/Src/usbd_core.c"
s = read(usb_core)
s = s.replace(
    "  USBD_LL_Init(pdev);\n\n  return USBD_OK;",
    "  /* 保留HAL初始化失败，禁止误报USB已启动。 */\n  return USBD_LL_Init(pdev);",
)
s = s.replace(
    "  USBD_LL_Start(pdev);\n\n  return USBD_OK;",
    "  /* 保留HAL启动失败状态。 */\n  return USBD_LL_Start(pdev);",
)
s = re.sub(
    r"(?m)^  pdev->pClass->DeInit\(pdev, \(uint8_t\)pdev->dev_config\);",
    "  /* 未枚举或已经清理时不再进入MSC BOT空对象。 */\n  if(pdev->pClass != NULL && pdev->pClassData != NULL)\n  {\n    pdev->pClass->DeInit(pdev, (uint8_t)pdev->dev_config);\n  }",
    s,
)
s = re.sub(
    r"(?m)^  pdev->pClass->DeInit\(pdev, cfgidx\);",
    "  /* 枚举前取消配置也须检查类对象。 */\n  if(pdev->pClass != NULL && pdev->pClassData != NULL)\n  {\n    pdev->pClass->DeInit(pdev, cfgidx);\n  }",
    s,
)
write(usb_core, s)
s = read("Middlewares/ST/STemWin/OS/GUI_X_OS.c")
s = s.replace(
    "  osMutexRelease(osSemaphore);",
    "  /* 这是事件信号量，必须使用信号量释放接口；互斥锁接口不能从换屏中断唤醒GUI。 */\n  osSemaphoreRelease(osSemaphore);",
)
write("Middlewares/ST/STemWin/OS/GUI_X_OS.c", s)


# 保留厂商版权头，替换厂商初始主循环；窗口布局与CreateWindow实现不动。
s = read("STemWin/App/GUI_App.c")
head = s[: s.index('#include "GUI_App.h"')]
head = re.sub(r"/\* 用户页面与底层的接合入口，页面控件仍由用户在GUIBuilder编辑。 \*/\n", "", head)
head = head.replace('Simple demo drawing "Hello world"', "用户两图界面与真实协议后台调度")
s = head + """/* 用户页面与底层的接合入口，页面控件仍由用户在GUIBuilder编辑。 */
#include "GUI_App.h"
#include "GUI.h"
#include "DIALOG.h"
#include "display_backend.h"
#include "display_board.h"
#include "cmsis_os.h"
/* 保存区独立于两块显存与GUI堆，使用8MiB SDRAM内的空闲区域。 */
#include "display_export.h"
#include "main.h"
extern volatile uint32_t display_presented_frames;
extern int Display_FrameReady(void);
extern WM_HWIN CreateWindow(void);

void GRAPHICS_MainTask(void)
{
    /* 接收已在默认任务启动；此处仅创建用户保留的窗口，不生成演示样本。 */
    Display_TouchInit();
    if (!CreateWindow())
        Display_Fatal(0x302);
    Display_ExportInit((uint8_t *)0xC0200000u, (uint16_t *)0xC0180000u);
    display_stage = 3;
    for (;;)
    {
        uint8_t saving;
        Display_BackendPoll();
        Display_TouchPoll();
        GUI_Exec();
        /* GUI完整执行后等行中断确认前台，再保存；导出状态机不会停止UART后台。 */
        saving = display_save_state;
        {
            uint32_t front, presented, key;
            int settled;
            const uint16_t *pixels;
            /* 三个状态须原子读取，防止行中断刚好交换后，旧地址配上新计数导致图数错帧。 */
            key = __get_PRIMASK();
            __disable_irq();
            front = LTDC_Layer1->CFBAR;
            presented = display_presented_frames;
            settled = Display_FrameReady();
            __set_PRIMASK(key);
            pixels =
                (front == 0xC0000000u || front == 0xC003FC00u) ? (const uint16_t *)front : NULL;
            Display_ExportPoll(pixels, presented, settled, HAL_GetTick());
        }
        if (saving && !display_save_state)
            Display_OnModel(Display_GetModel(), HAL_GetTick());
        osDelay(1);
    }
}
"""
write("STemWin/App/GUI_App.c", s)

s = read("Core/Src/freertos.c")
s = section(
    s,
    "Includes",
    '/* 堆/栈故障记录明确故障码，不使用空钩子继续运行。 */\n#include "display_board.h"',
)
for name, code in [
    ("vApplicationMallocFailedHook", "0x502"),
    ("vApplicationStackOverflowHook", "0x501"),
]:
    pattern = r"(__weak void " + name + r"\([^)]*\)\s*\{).*?(\n\})"
    body = "\n  /* RTOS内存错误立即停止，保留故障码供调试器读取。 */\n"
    if name.endswith("StackOverflowHook"):
        body += "  (void)xTask;(void)pcTaskName;\n"
    s, n = re.subn(
        pattern, lambda m: m[1] + body + "  Display_Fatal(" + code + ");" + m[2], s, flags=re.S
    )
    if n != 1:
        raise RuntimeError("找不到内存故障钩子 " + name)
write("Core/Src/freertos.c", s)

s = read("EWARM/stm32f746xx_flash.icf")
s = re.sub(r"(__ICFEDIT_region_RAM_end__\s*=\s*)0x[0-9A-Fa-f]+;", r"\g<1>0x2003FFFF;", s)
tag = "/* Display DMA SRAM reservation */"
if tag in s:
    s = s[: s.index(tag)]
s = (
    s.rstrip()
    + "\n\n"
    + tag
    + "\n/* DMA不访问DTCM，保留8KiB专用SRAM并禁止启动时初始化旧缓冲。 */\ndo not initialize { section .scope_dma };\nplace at address mem:0x20040000 { section .scope_dma };\n"
)
s += "\n/* SD的DMA专用SRAM紧接UART区，不占DTCM及显存。 */\ndo not initialize { section .sd_dma };\nplace at address mem:0x20042000 { section .sd_dma };\n"
write("EWARM/stm32f746xx_flash.icf", s)

path = P / "EWARM/xiansd.ewp"
raw = path.read_text(encoding="utf-8-sig")
# 本机5.4批处理可能生成$PROJ_DIR$/../C:/...，并退回ARM7默认设置。
# 检测这一明确异常时恢复用户原来构建成功的IAR8.32模板，而非把坏路径继续传下去。
repair_iar = bool(re.search(r"\.\.[\\/][A-Za-z]:", raw))
tree = ET.parse(P / "tools/iar_template.ewp" if repair_iar else path)
root = tree.getroot()
for group in list(root.findall("group")):
    if group.findtext("name") == "DisplayBackend":
        root.remove(group)
group = ET.SubElement(root, "group")
ET.SubElement(group, "name").text = "DisplayBackend"
# 页面绑定与后台一起链接，CubeMX重生成后仍可创建并驱动用户两图。
for name in [
    "scope_core",
    "scope_uart_legacy",
    "display_backend",
    "display_board",
    "display_touch",
    "display_view",
]:
    f = ET.SubElement(group, "file")
    ET.SubElement(f, "name").text = "$PROJ_DIR$/../Core/Src/" + name + ".c"
if repair_iar:
    # 模板恢复后仍保留用户后来添加的页面和业务源文件，避免恢复时静默漏编译。
    known = {
        Path((f.findtext("name") or "").replace("$PROJ_DIR$", str(P / "EWARM"))).resolve()
        for f in root.iter("file")
    }
    additions = ET.SubElement(root, "group")
    ET.SubElement(additions, "name").text = "UserAddedSources"
    for folder in ["Core/Src", "STemWin/App"]:
        for source in sorted((P / folder).glob("*.c")):
            if source.resolve() not in known:
                f = ET.SubElement(additions, "file")
                ET.SubElement(f, "name").text = "$PROJ_DIR$/../" + source.relative_to(P).as_posix()
                known.add(source.resolve())
    if not additions.findall("file"):
        root.remove(additions)
    print(
        "Repaired invalid CubeMX IAR paths using verified Cortex-M7 template; user GUI sources preserved."
    )
# 提高题模块及同版本ST USB Device文件显式链接，不启用遗留USB_HOST。
for old in list(root.findall("group")):
    if old.findtext("name") == "AdvancedFeatures":
        root.remove(old)
advanced = ET.SubElement(root, "group")
ET.SubElement(advanced, "name").text = "AdvancedFeatures"
existing = {f.findtext("name") for f in root.iter("file")}
files = [
    "Core/Src/scope_measure.c",
    "Core/Src/scope_storage.c",
    "Core/Src/display_usb.c",
    "Core/Src/display_export.c",
    "STemWin/App/MeasureDLG.c",
    "USB_DEVICE/App/usbd_desc.c",
    "USB_DEVICE/Target/usbd_conf.c",
]
files += [
    "Core/Src/display_sd.c",
    "Core/Src/scope_archive.c",
    "Middlewares/Third_Party/FatFs/src/ff.c",
    "Drivers/STM32F7xx_HAL_Driver/Src/stm32f7xx_hal_sd.c",
    "Drivers/STM32F7xx_HAL_Driver/Src/stm32f7xx_ll_sdmmc.c",
]
files += [
    "Middlewares/ST/STM32_USB_Device_Library/Core/Src/" + n + ".c"
    for n in ["usbd_core", "usbd_ctlreq", "usbd_ioreq"]
]
files += [
    "Middlewares/ST/STM32_USB_Device_Library/Class/MSC/Src/" + n + ".c"
    for n in ["usbd_msc", "usbd_msc_bot", "usbd_msc_data", "usbd_msc_scsi"]
]
files += [
    "Drivers/STM32F7xx_HAL_Driver/Src/" + n + ".c"
    for n in ["stm32f7xx_hal_pcd", "stm32f7xx_hal_pcd_ex", "stm32f7xx_ll_usb"]
]
for rel in files:
    name = "$PROJ_DIR$/../" + rel
    if name not in existing:
        f = ET.SubElement(advanced, "file")
        ET.SubElement(f, "name").text = name
        existing.add(name)
for opt in root.iter("option"):
    if opt.findtext("name") == "CCIncludePath2":
        for rel in [
            "FATFS/Target",
            "Middlewares/Third_Party/FatFs/src",
            "USB_DEVICE/App",
            "USB_DEVICE/Target",
            "Middlewares/ST/STM32_USB_Device_Library/Core/Inc",
            "Middlewares/ST/STM32_USB_Device_Library/Class/MSC/Inc",
        ]:
            name = "$PROJ_DIR$/../" + rel
            if name not in [x.text for x in opt.findall("state")]:
                ET.SubElement(opt, "state").text = name
ET.indent(tree, space="  ")
tree.write(path, encoding="UTF-8", xml_declaration=True)

s = read("xiansd.ioc")
for key, value in [
    ("Dma.USART6_RX.0.Priority", "DMA_PRIORITY_HIGH"),
    ("GRAPHICS.GUI_Num_KBYTES", "512"),
    ("GRAPHICS.DMA2D_Graphics-STemWin", "0"),
]:
    s = re.sub(r"^" + re.escape(key) + r"=.*$", key + "=" + value, s, flags=re.M)
for name in ["USART6", "DMA2_Stream1"]:
    s = re.sub(r"^(NVIC\." + name + r"_IRQn=true\\:)\d+", r"\g<1>6", s, flags=re.M)
write("xiansd.ioc", s)
print(
    "Restored: UART legacy/IRQ, external GUI heap, refresh, RTOS lifecycle, DMA SRAM. WindowDLG untouched."
)
