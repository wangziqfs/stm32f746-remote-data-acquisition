from __future__ import annotations

from datetime import date
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor


OUT_DIR = Path(__file__).resolve().parent
SYSTEM_DOC = OUT_DIR / "远程数据采集发送系统完整设计文档.docx"
UART_DOC = OUT_DIR / "远程数据采集系统串口发送协议设计文档.docx"

FONT_CN = "Microsoft YaHei"
FONT_CODE = "Consolas"
COLOR_BLACK = "000000"
COLOR_NAVY = "1F4E78"
COLOR_LIGHT_BLUE = "D9EAF7"
COLOR_PALE_BLUE = "EEF5FA"
COLOR_PALE_GRAY = "F5F6F7"
COLOR_BORDER = "D9D9D9"
COLOR_WHITE = "FFFFFF"


def set_run_font(run, name=FONT_CN, size=None, bold=None, color=COLOR_BLACK):
    run.font.name = name
    run._element.get_or_add_rPr().rFonts.set(qn("w:eastAsia"), name)
    run._element.get_or_add_rPr().rFonts.set(qn("w:ascii"), name)
    run._element.get_or_add_rPr().rFonts.set(qn("w:hAnsi"), name)
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color:
        run.font.color.rgb = RGBColor.from_string(color)


def set_cell_shading(cell, fill):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = tc_pr.find(qn("w:shd"))
    if shd is None:
        shd = OxmlElement("w:shd")
        tc_pr.append(shd)
    shd.set(qn("w:fill"), fill)


def set_cell_margins(cell, top=90, start=110, bottom=90, end=110):
    tc = cell._tc
    tc_pr = tc.get_or_add_tcPr()
    tc_mar = tc_pr.first_child_found_in("w:tcMar")
    if tc_mar is None:
        tc_mar = OxmlElement("w:tcMar")
        tc_pr.append(tc_mar)
    for margin, value in (("top", top), ("start", start), ("bottom", bottom), ("end", end)):
        node = tc_mar.find(qn(f"w:{margin}"))
        if node is None:
            node = OxmlElement(f"w:{margin}")
            tc_mar.append(node)
        node.set(qn("w:w"), str(value))
        node.set(qn("w:type"), "dxa")


def set_table_borders(table, color=COLOR_BORDER, size=6):
    tbl_pr = table._tbl.tblPr
    borders = tbl_pr.first_child_found_in("w:tblBorders")
    if borders is None:
        borders = OxmlElement("w:tblBorders")
        tbl_pr.append(borders)
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        tag = f"w:{edge}"
        element = borders.find(qn(tag))
        if element is None:
            element = OxmlElement(tag)
            borders.append(element)
        element.set(qn("w:val"), "single")
        element.set(qn("w:sz"), str(size))
        element.set(qn("w:space"), "0")
        element.set(qn("w:color"), color)


def repeat_header(row):
    tr_pr = row._tr.get_or_add_trPr()
    tbl_header = OxmlElement("w:tblHeader")
    tbl_header.set(qn("w:val"), "true")
    tr_pr.append(tbl_header)


def set_repeat_header_and_no_split(table):
    repeat_header(table.rows[0])
    for row in table.rows:
        tr_pr = row._tr.get_or_add_trPr()
        cant_split = OxmlElement("w:cantSplit")
        tr_pr.append(cant_split)


def set_cell_text(cell, text, *, bold=False, color=COLOR_BLACK, size=9.5,
                  align=WD_ALIGN_PARAGRAPH.LEFT, font=FONT_CN):
    cell.text = ""
    p = cell.paragraphs[0]
    p.alignment = align
    p.paragraph_format.space_before = Pt(0)
    p.paragraph_format.space_after = Pt(0)
    p.paragraph_format.line_spacing = 1.15
    r = p.add_run(str(text))
    set_run_font(r, font, size, bold, color)
    cell.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
    set_cell_margins(cell)


def add_table(doc, headers, rows, widths=None, alignments=None):
    table = doc.add_table(rows=1, cols=len(headers))
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    set_table_borders(table)
    header = table.rows[0].cells
    for i, label in enumerate(headers):
        set_cell_text(header[i], label, bold=True, color=COLOR_WHITE, size=9.5,
                      align=WD_ALIGN_PARAGRAPH.CENTER)
        set_cell_shading(header[i], COLOR_NAVY)
        if widths:
            header[i].width = Inches(widths[i])
    for row_index, values in enumerate(rows):
        cells = table.add_row().cells
        for i, value in enumerate(values):
            alignment = (alignments[i] if alignments else
                         WD_ALIGN_PARAGRAPH.LEFT)
            set_cell_text(cells[i], value, align=alignment)
            if row_index % 2 == 1:
                set_cell_shading(cells[i], COLOR_PALE_BLUE)
            if widths:
                cells[i].width = Inches(widths[i])
    set_repeat_header_and_no_split(table)
    doc.add_paragraph().paragraph_format.space_after = Pt(1)
    return table


def add_field(run, instruction):
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = instruction
    separate = OxmlElement("w:fldChar")
    separate.set(qn("w:fldCharType"), "separate")
    text = OxmlElement("w:t")
    text.text = "1"
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    run._r.extend([begin, instr, separate, text, end])


def configure_document(doc, short_title):
    section = doc.sections[0]
    section.page_width = Inches(8.5)
    section.page_height = Inches(11)
    section.top_margin = Inches(0.72)
    section.bottom_margin = Inches(0.68)
    section.left_margin = Inches(0.78)
    section.right_margin = Inches(0.78)
    section.header_distance = Inches(0.3)
    section.footer_distance = Inches(0.3)

    styles = doc.styles
    normal = styles["Normal"]
    normal.font.name = FONT_CN
    normal._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_CN)
    normal.font.size = Pt(10.5)
    normal.font.color.rgb = RGBColor.from_string(COLOR_BLACK)
    normal.paragraph_format.space_after = Pt(5)
    normal.paragraph_format.line_spacing = 1.3

    title = styles["Title"]
    title.font.name = FONT_CN
    title._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_CN)
    title.font.size = Pt(26)
    title.font.bold = True
    title.font.color.rgb = RGBColor.from_string(COLOR_BLACK)
    title.paragraph_format.space_after = Pt(14)

    for name, size, before, after in (
        ("Heading 1", 16, 15, 7),
        ("Heading 2", 13, 11, 5),
        ("Heading 3", 11, 8, 4),
    ):
        style = styles[name]
        style.font.name = FONT_CN
        style._element.rPr.rFonts.set(qn("w:eastAsia"), FONT_CN)
        style.font.size = Pt(size)
        style.font.bold = True
        style.font.color.rgb = RGBColor.from_string(COLOR_BLACK)
        style.paragraph_format.space_before = Pt(before)
        style.paragraph_format.space_after = Pt(after)
        style.paragraph_format.keep_with_next = True

    header = section.header.paragraphs[0]
    header.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    hr = header.add_run(short_title)
    set_run_font(hr, FONT_CN, 8.5, False, "666666")

    footer = section.footer.paragraphs[0]
    footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
    fr = footer.add_run("第 ")
    set_run_font(fr, FONT_CN, 8.5, False, "666666")
    page_run = footer.add_run()
    set_run_font(page_run, FONT_CN, 8.5, False, "666666")
    add_field(page_run, "PAGE")
    fr2 = footer.add_run(" 页")
    set_run_font(fr2, FONT_CN, 8.5, False, "666666")

    core = doc.core_properties
    core.title = short_title
    core.subject = "STM32F746 数据采集与串口发送"
    core.author = "Data_send 工程"
    core.keywords = "STM32F746 ADC DMA PWM UART 数据采集"


def add_cover(doc, title, subtitle, audience):
    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(82)
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run(title)
    set_run_font(r, FONT_CN, 26, True)
    p.style = doc.styles["Title"]

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_after = Pt(34)
    r = p.add_run(subtitle)
    set_run_font(r, FONT_CN, 14, False, "404040")

    rows = [
        ("工程名称", "Data_send"),
        ("目标平台", "STM32F746-DISCO  STM32F746NGHx"),
        ("适用对象", audience),
        ("文档版本", "1.0"),
        ("生成日期", date.today().isoformat()),
    ]
    table = doc.add_table(rows=0, cols=2)
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False
    set_table_borders(table)
    for i, (key, value) in enumerate(rows):
        cells = table.add_row().cells
        set_cell_text(cells[0], key, bold=True, align=WD_ALIGN_PARAGRAPH.CENTER,
                      size=10.5)
        set_cell_text(cells[1], value, size=10.5)
        cells[0].width = Inches(1.55)
        cells[1].width = Inches(4.65)
        set_cell_shading(cells[0], COLOR_LIGHT_BLUE)
        if i % 2 == 1:
            set_cell_shading(cells[1], COLOR_PALE_GRAY)

    p = doc.add_paragraph()
    p.paragraph_format.space_before = Pt(34)
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("以当前工程源码与 CubeMX 配置为准")
    set_run_font(r, FONT_CN, 10, False, "666666")
    doc.add_page_break()


def add_heading(doc, text, level=1):
    return doc.add_heading(text, level=level)


def add_body(doc, text, *, bold_lead=None, indent=True):
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    if indent:
        p.paragraph_format.first_line_indent = Pt(21)
    if bold_lead and text.startswith(bold_lead):
        lead = p.add_run(bold_lead)
        set_run_font(lead, FONT_CN, 10.5, True)
        body = p.add_run(text[len(bold_lead):])
        set_run_font(body, FONT_CN, 10.5)
    else:
        run = p.add_run(text)
        set_run_font(run, FONT_CN, 10.5)
    return p


def add_bullets(doc, items, level=0):
    for item in items:
        p = doc.add_paragraph(style="List Bullet")
        p.paragraph_format.left_indent = Inches(0.26 + 0.22 * level)
        p.paragraph_format.first_line_indent = Inches(-0.16)
        p.paragraph_format.space_after = Pt(3)
        r = p.add_run(item)
        set_run_font(r, FONT_CN, 10.5)


def add_numbered(doc, items):
    for item in items:
        p = doc.add_paragraph(style="List Number")
        p.paragraph_format.left_indent = Inches(0.3)
        p.paragraph_format.first_line_indent = Inches(-0.18)
        p.paragraph_format.space_after = Pt(3)
        r = p.add_run(item)
        set_run_font(r, FONT_CN, 10.5)


def add_code(doc, lines):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Inches(0.28)
    p.paragraph_format.right_indent = Inches(0.2)
    p.paragraph_format.space_before = Pt(4)
    p.paragraph_format.space_after = Pt(7)
    p.paragraph_format.line_spacing = 1.05
    p_pr = p._p.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:fill"), COLOR_PALE_GRAY)
    p_pr.append(shd)
    for idx, line in enumerate(lines):
        if idx:
            p.add_run().add_break()
        r = p.add_run(line)
        set_run_font(r, FONT_CODE, 9, False)
    return p


def add_document_map(doc, items):
    add_heading(doc, "文档导读", 1)
    add_body(doc, "本文档按照系统目标、硬件配置、软件结构、数据流程、通信协议和实现约束组织内容。读者可先阅读下表，再按工作职责定位到相应章节。")
    add_table(doc, ["读者", "建议重点"], items, [1.7, 4.9])


def build_system_document():
    doc = Document()
    configure_document(doc, "远程数据采集发送系统完整设计文档")
    add_cover(
        doc,
        "远程数据采集发送系统完整设计文档",
        "STM32F746-DISCO 采集端",
        "采集端开发  系统联调  课程设计验收",
    )

    add_heading(doc, "设计结论与范围", 1)
    add_body(doc, "本工程以 STM32F746-DISCO 为采集端，完成两路模拟量、三路数字量的定时采集，生成一路可调频率的 PWM 信号，并通过 USART6 按 40 ms 周期向另一块单片机发送已处理数据。ADC3 由 TIM2 更新事件统一触发并使用循环 DMA；数字输入在同一个 TIM2 更新中断中读取，因此五路数据使用同一采样节拍。LCD 仅用于开发板本地观察，独立封装，不属于最终发送系统的必要组成部分。")
    add_body(doc, "当前实现采用 50 点数据块。扫描时间表示采满每通道 50 点所需的总时间，可通过串口命令选择 10 ms、5 ms 或 1 ms。模拟通道在发送前换算为毫伏，数字通道按位压缩。串口协议使用双字节帧头和长度字段，不包含 CRC、帧序号或应答。")

    add_document_map(doc, [
        ("采集端开发者", "系统结构  外设参数  数据缓冲和回调  主循环处理"),
        ("接收端开发者", "串口接口概览  数据格式  时序约束；详细内容见独立串口文档"),
        ("验收与维护人员", "功能边界  资源分配  可选 LCD 模块  已知约束"),
    ])

    add_heading(doc, "1 系统目标与功能边界", 1)
    add_heading(doc, "1.1 基础功能", 2)
    add_bullets(doc, [
        "CH1 采集 ADC3_IN8，输入引脚 PF10；CH2 采集 ADC3_IN0，输入引脚 PA0。",
        "CH3、CH4、CH5 分别从 PI3、PI2、PG7 读取 3.3 V 数字电平。",
        "TIM2 产生统一采样时基，同时触发 ADC3 并驱动数字量采样。",
        "TIM1_CH1 在 PA8 输出 50% 占空比 PWM，默认频率 1 kHz。",
        "USART6 接收单字节控制命令，并通过 DMA 发送动态长度数据帧。",
        "板载 480×272 LCD 可显示五路波形，但与采集和发送逻辑分离。",
    ])
    add_heading(doc, "1.2 不在当前实现范围内的功能", 2)
    add_bullets(doc, [
        "数据帧差错校验、帧序号、丢帧检测、命令应答与重传。",
        "将每个采样块全部无间断传输到接收端。当前发送的是 40 ms 时刻的最新 50 点快照。",
        "数字输入硬件滤波、边沿时间戳和输入捕获测频。",
        "LCD 作为最终产品必需功能。",
    ])

    add_heading(doc, "2 总体架构", 1)
    add_body(doc, "系统由采样时基、模拟采集、数字采集、数据处理、PWM 输出、串口通信和可选显示七个模块组成。TIM2 是采集路径的唯一时基，TIM3 是串口发送节拍的独立时基。主循环只执行轻量状态处理，DMA 和中断负责数据搬运与事件通知。")
    add_table(doc, ["层次", "模块", "作用"], [
        ("硬件输入输出", "PF10  PA0  PI3  PI2  PG7  PA8  PC6  PC7", "接入模拟量 数字量 PWM 和串口信号"),
        ("采样时基", "TIM2", "产生更新事件 触发 ADC3 并进入数字采样回调"),
        ("数据搬运", "ADC3 与 DMA2 Stream0", "交错搬运两路 ADC 原始值到循环缓冲区"),
        ("块处理", "function.c", "拆分通道 换算毫伏 计算平均值 压缩数字位"),
        ("发送节拍", "TIM3", "每 40 ms 设置一次待发送标志"),
        ("通信", "USART6 与 DMA2 Stream6", "中断接收命令 DMA 发送数据帧"),
        ("可选显示", "Debug_lcd 和 Debug_lcd_port", "复制 50 点快照并显示波形"),
    ], [1.05, 2.2, 3.35])

    add_heading(doc, "2.1 数据流", 2)
    add_code(doc, [
        "TIM2 Update",
        "  +--> ADC3 扫描 CH1 和 CH2 --> DMA 循环缓冲 --> 半满/全满回调 --> 模拟数据处理",
        "  +--> TIM2 中断读取 CH3 CH4 CH5 --> 数字循环缓冲 --> 半块/整块标志 --> 位压缩",
        "TIM3 Update --> UART_send_ready --> 组帧 --> USART6 TX DMA --> Tx_ready",
        "USART6 RX 中断 --> A 至 H 命令 --> 通道开关或扫描时间设置",
    ])

    add_heading(doc, "3 硬件资源与引脚分配", 1)
    add_table(doc, ["功能", "MCU 资源", "引脚", "配置"], [
        ("CH1 模拟输入", "ADC3_IN8 Rank 1", "PF10", "模拟输入 无上下拉"),
        ("CH2 模拟输入", "ADC3_IN0 Rank 2", "PA0", "模拟输入 无上下拉"),
        ("CH3 数字输入", "GPIO", "PI3", "输入 无上下拉"),
        ("CH4 数字输入", "GPIO", "PI2", "输入 无上下拉"),
        ("CH5 数字输入", "GPIO", "PG7", "输入 无上下拉"),
        ("PWM 输出", "TIM1_CH1", "PA8", "复用推挽 PWM1"),
        ("串口发送", "USART6_TX", "PC6", "AF8 推挽 115200"),
        ("串口接收", "USART6_RX", "PC7", "AF8 无上下拉"),
    ], [1.35, 1.75, 0.85, 2.65], [WD_ALIGN_PARAGRAPH.LEFT, WD_ALIGN_PARAGRAPH.LEFT, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])
    add_body(doc, "串口连接另一块 3.3 V 单片机时，应共地并交叉连接 TX 与 RX。若只需要采集端发送数据，至少连接采集端 PC6 到接收端 RX，同时仍建议保留接收端 TX 到 PC7 以发送控制命令。")

    add_heading(doc, "4 时钟与定时设计", 1)
    add_heading(doc, "4.1 系统时钟", 2)
    add_body(doc, "外部 25 MHz HSE 经 PLL 配置后产生 216 MHz 系统时钟。AHB 为 216 MHz，APB1 为 54 MHz，APB2 为 108 MHz；当 APB 预分频不为 1 时，定时器内核时钟为对应 PCLK 的两倍，因此 TIM2 和 TIM3 的时钟为 108 MHz，TIM1 的时钟为 216 MHz。")
    add_heading(doc, "4.2 TIM2 采样时基", 2)
    add_body(doc, "TIM2 预分频寄存器值为 107，即实际分频系数 108，计数频率为 1 MHz。更新事件被选择为 TRGO，因此每个计数周期结束时同时触发一次 ADC3 扫描。初始自动重装载值为 199，对应 200 μs 采样间隔和每通道 5 kS/s。")
    add_table(doc, ["扫描时间", "50 点总时长", "单点间隔", "每通道采样率", "TIM2 ARR"], [
        ("10 ms", "10000 μs", "200 μs", "5 kS/s", "199"),
        ("5 ms", "5000 μs", "100 μs", "10 kS/s", "99"),
        ("1 ms", "1000 μs", "20 μs", "50 kS/s", "19"),
    ], [1.0, 1.25, 1.15, 1.55, 0.9], [WD_ALIGN_PARAGRAPH.CENTER] * 5)
    add_body(doc, "set_scan_time 接收的是整块扫描时间，先除以 50 得到单点周期，再通过 HAL_TIM_Base_Init 和 HAL_TIMEx_MasterConfigSynchronization 重配置 TIM2。该函数不直接改写定时器控制寄存器。")
    add_heading(doc, "4.3 TIM3 串口发送节拍", 2)
    add_body(doc, "TIM3 同样以 1 MHz 计数，预分频寄存器为 107，自动重装载值为 39999，因此每 40 ms 产生一次中断。回调只设置 UART_send_ready，实际组帧和启动 DMA 在主循环中进行。")
    add_heading(doc, "4.4 TIM1 PWM", 2)
    add_body(doc, "TIM1 以 216 MHz 为输入时钟，预分频寄存器为 215，计数频率为 1 MHz。默认 ARR 为 999、CCR1 为 500，得到约 1 kHz、50% 占空比输出。PWM_set_frequency 根据目标频率重新计算周期计数，并通过 HAL PWM 接口停止、初始化和重配通道。")

    add_heading(doc, "5 模拟量采集设计", 1)
    add_heading(doc, "5.1 ADC3 配置", 2)
    add_table(doc, ["参数", "设置"], [
        ("分辨率与对齐", "12 位 右对齐"),
        ("扫描模式", "使能 两个规则通道"),
        ("连续模式", "关闭"),
        ("外部触发", "TIM2 TRGO 上升沿"),
        ("转换顺序", "Rank 1 ADC3_IN8  Rank 2 ADC3_IN0"),
        ("采样时间", "两个通道均为 56 cycles"),
        ("DMA 连续请求", "使能"),
        ("EOC", "单次转换结束"),
    ], [2.0, 4.6])
    add_heading(doc, "5.2 DMA 与缓冲区", 2)
    add_body(doc, "ADC3 使用 DMA2 Stream0 Channel 2，方向为外设到存储器，外设和存储器数据宽度均为 halfword，存储器地址递增，循环模式。ADC_buffer 包含 200 个 uint16_t 元素，表示 100 个双通道采样时刻。DMA 写入顺序如下。")
    add_code(doc, [
        "ADC_buffer[0] = CH1 点0    ADC_buffer[1] = CH2 点0",
        "ADC_buffer[2] = CH1 点1    ADC_buffer[3] = CH2 点1",
        "...",
        "ADC_buffer[198] = CH1 点99  ADC_buffer[199] = CH2 点99",
    ])
    add_body(doc, "DMA 半满回调表示前 50 个双通道采样时刻已完成，DMA 全满回调表示后 50 个采样时刻已完成。回调分别设置 CH1_ready_0 或 CH1_ready_1，以及 CH2_ready_0 或 CH2_ready_1。回调不做换算，避免延长中断执行时间。")
    add_heading(doc, "5.3 数据处理", 2)
    add_body(doc, "CH1_process 和 CH2_process 在主循环中检查各自就绪标志，并调用对应 dataprocess 函数。每个处理函数提取 50 个本通道原始值，按 raw × 3300 ÷ 4095 换算为毫伏，写入 CH1_data 或 CH2_data，同时计算原始平均值及平均电压。串口发送和 LCD 显示均使用毫伏数组。")

    add_heading(doc, "6 数字量采集设计", 1)
    add_body(doc, "CH3、CH4、CH5 不使用输入捕获，而是在每次 TIM2 更新中断内调用 HAL_GPIO_ReadPin。该设计适用于在统一采样时刻记录三路电平状态，并使数字波形与 ADC 触发节拍一致。数字处理与 CH1、CH2 的块处理相互独立，只共享 TIM2 的采样时基。")
    add_body(doc, "三个原始缓冲区各含 100 个 uint8_t 元素。当 digital_index 到达 50 时设置 digital_ready_0，到达 100 时设置 digital_ready_1 并回绕到 0。digital_dataprocess 将同一时刻的三个电平压缩到一个字节。")
    add_table(doc, ["位", "通道", "值为 1 的含义"], [
        ("bit 0", "CH3", "PI3 为高电平"),
        ("bit 1", "CH4", "PI2 为高电平"),
        ("bit 2", "CH5", "PG7 为高电平"),
        ("bit 3 至 bit 7", "保留", "当前恒为 0"),
    ], [1.25, 1.35, 4.0], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])

    add_heading(doc, "7 串口通信设计概览", 1)
    add_body(doc, "USART6 配置为 115200 bit/s、8 数据位、无校验、1 停止位、无硬件流控。接收采用单字节中断，发送采用 DMA2 Stream6 Channel 5 的普通模式。发送帧由通道使能状态决定长度，最长 258 字节。详细字节定义、接收端解析步骤和示例见配套的串口发送协议设计文档。")
    add_table(doc, ["命令", "功能"], [
        ("A", "切换 CH1 发送开关"),
        ("B", "切换 CH2 发送开关"),
        ("C", "切换 CH3 发送开关"),
        ("D", "切换 CH4 发送开关"),
        ("E", "切换 CH5 发送开关"),
        ("F", "设置 50 点扫描时间为 10 ms"),
        ("G", "设置 50 点扫描时间为 5 ms"),
        ("H", "设置 50 点扫描时间为 1 ms"),
    ], [1.0, 5.6], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])
    add_body(doc, "A 至 E 每接收一次就将对应计数器加一，并以计数值除以 2 的余数决定开关状态。F 至 H 直接修改扫描时间，不采用计数器。命令为大写 ASCII 单字节，不需要结束符；当前协议没有命令应答。")

    add_heading(doc, "8 软件结构", 1)
    add_table(doc, ["文件", "职责"], [
        ("Core Src main.c", "系统时钟 外设初始化 启动顺序 主循环"),
        ("Core Inc function.h", "采样参数 数据结构和处理函数声明"),
        ("Core Src function.c", "模拟与数字数据处理 扫描时间 PWM 回调"),
        ("Core Inc send_uart.h", "串口协议常量 命令计数结构和接口"),
        ("Core Src send_uart.c", "命令解析 组帧 接收中断和发送 DMA"),
        ("Core Inc Debug_lcd.h", "可选显示模块公共接口和开关"),
        ("Core Src Debug_lcd.c", "波形快照 坐标换算和刷新调度"),
        ("Core Src Debug_lcd_port.c", "LCD SDRAM LTDC DMA2D 与绘图底层"),
        ("Data_send.ioc", "除显示模块外的 CubeMX 外设与引脚配置"),
    ], [2.45, 4.15])
    add_heading(doc, "8.1 关键数据结构", 2)
    add_body(doc, "Ready_flag 集中保存两个模拟通道的前后半块标志、数字数据前后半块标志、串口 DMA 空闲标志 Tx_ready 和 40 ms 到期标志 UART_send_ready。Command_count 保存 A 至 E 五个命令的接收次数。channel_enable[5] 记录五个通道是否装入数据帧。")
    add_heading(doc, "8.2 初始化顺序", 2)
    add_numbered(doc, [
        "配置 MPU，初始化 HAL 和 216 MHz 系统时钟。",
        "初始化 GPIO、DMA、ADC3、TIM1、TIM2、TIM3 和 USART6。",
        "启动 ADC3 循环 DMA，缓冲区长度为 200 个 halfword。",
        "启动 TIM2 和 TIM3 基本定时器中断。",
        "以默认 1 kHz 启动 TIM1_CH1 PWM。",
        "启动 USART6 单字节中断接收。",
        "初始化可选 LCD 显示模块。",
    ])
    add_heading(doc, "8.3 主循环", 2)
    add_code(doc, [
        "CH1_process();",
        "CH2_process();",
        "digital_data_process();",
        "Send_uart_process();",
        "Debug_LCD_Process(CH1_data, CH2_data, digital_data);",
    ])
    add_body(doc, "主循环不等待 DMA 完成，也不使用阻塞串口发送。所有处理函数均通过标志判断是否有工作。ADC 回调只设置模拟块标志，TIM2 回调采样数字量，TIM3 回调设置发送标志，USART6 回调处理命令或释放发送状态。工程未实现 ADC 错误回调。")

    add_heading(doc, "9 可选 LCD 显示模块与解耦", 1)
    add_body(doc, "LCD 模块用于开发阶段在板载 480×272 屏幕上显示 CH1、CH2 和 CH3 至 CH5 的 50 点波形。它每 50 ms 复制一次已处理数组，随后重绘网格和曲线。显示代码不参与采集时序、通道处理、串口组帧或命令控制。")
    add_body(doc, "要从最终发送工程中移除显示功能，可删除 main.c 中 Debug_lcd.h 的包含、Debug_LCD_Init 调用和 Debug_LCD_Process 调用，再从工程构建中排除 Debug_lcd.c、Debug_lcd_port.c 及对应头文件。ADC、TIM、PWM、GPIO 和 USART6 的 CubeMX 配置不依赖这些文件。板载显示所需的 SDRAM、LTDC、DMA2D 初始化由端口层自行完成，不写入 Data_send.ioc。")

    add_heading(doc, "10 数据一致性与运行约束", 1)
    add_heading(doc, "10.1 采样与发送速率的关系", 2)
    add_body(doc, "TIM3 固定每 40 ms触发一次发送，而一个采样块只包含 50 点。因此发送帧中的每一路数据在块内连续，但相邻发送帧之间不保证连续覆盖所有采样点。以 10 ms 扫描时间为例，40 ms 内形成约 4 个块，实际发送最新块；5 ms 和 1 ms 模式下省略的中间块更多。该行为是当前方案的明确取舍。")
    add_heading(doc, "10.2 串口带宽", 2)
    add_body(doc, "全通道帧长度为 258 字节。115200 bit/s、8N1 条件下每字节占 10 bit，单帧线缆传输时间约为 22.4 ms，低于 40 ms 发送周期。若试图在 10 ms 扫描模式下发送每一个完整块，所需吞吐约为 25.8 kB/s，超过当前串口的有效上限约 11.52 kB/s，因此当前快照策略可避免持续拥塞。")
    add_heading(doc, "10.3 协议完整性", 2)
    add_body(doc, "当前帧没有 CRC，接收端无法可靠识别单比特错误；没有帧序号，无法直接判断丢帧或乱序；控制命令没有应答，发送方也无法确认命令是否执行。接收端必须依赖 0xAA 0x55 帧头、固定帧类型、通道掩码和长度公式完成基本同步与合理性校验。")
    add_heading(doc, "10.4 中断与优先级", 2)
    add_body(doc, "TIM2、ADC DMA、USART6、USART6 TX DMA 的抢占优先级为 0，TIM3 为 1。TIM2 回调包含三次 GPIO 读取，其他回调仅设置标志或处理单字节命令。需要扩展功能时，应继续避免在高优先级回调中执行长循环、阻塞发送或显示刷新。")

    add_heading(doc, "11 CubeMX 配置摘要", 1)
    add_table(doc, ["外设", "核心参数", "中断与 DMA"], [
        ("ADC3", "2 通道 扫描 非连续 TIM2 TRGO 上升沿", "DMA2 Stream0 Channel2 循环 halfword"),
        ("TIM1", "PSC 215 ARR 999 CH1 PWM1 Pulse 500", "无周期中断"),
        ("TIM2", "PSC 107 ARR 199 TRGO Update", "TIM2_IRQn 优先级 0"),
        ("TIM3", "PSC 107 ARR 39999", "TIM3_IRQn 优先级 1"),
        ("USART6", "115200 8N1 TX RX 无流控", "RX 中断 TX DMA2 Stream6 Channel5"),
        ("GPIO", "PI3 PI2 PG7 输入 无上下拉", "在 TIM2 周期回调采样"),
    ], [1.05, 3.25, 2.3])
    add_body(doc, "Data_send.ioc 已包含上述非显示外设配置。代码生成后，应保留 USER CODE 区域中的启动顺序、TIM2 DAC 时钟勘误规避代码和用户模块调用。")

    add_heading(doc, "12 接口与维护约定", 1)
    add_bullets(doc, [
        "ADC_CHANNEL_BUFFER_SIZE 固定为 50 时，扫描时间换算、帧点数和最大帧长度保持一致。若修改该值，必须同步核算 DMA 长度、串口缓冲区和接收端协议。",
        "CH1_data 和 CH2_data 的单位是毫伏，范围按 3.3 V 参考电压换算为 0 至 3300。",
        "digital_data 的 bit 0、bit 1、bit 2 分别对应 CH3、CH4、CH5。",
        "发送通道开关只影响组帧，不停止底层采样。即使通道关闭，ADC 和 GPIO 采样仍持续运行。",
        "屏幕模块可以整体删除，不应把采样和串口逻辑迁入显示文件。",
        "若增加 CRC、序号或应答，必须同步升级采集端与接收端，并调整帧头长度和最大缓冲区。",
    ])

    add_heading(doc, "附录 A 关键参数速查", 1)
    add_table(doc, ["项目", "当前值"], [
        ("MCU", "STM32F746NGHx"),
        ("系统时钟", "216 MHz"),
        ("模拟通道", "CH1 PF10 ADC3_IN8  CH2 PA0 ADC3_IN0"),
        ("数字通道", "CH3 PI3  CH4 PI2  CH5 PG7"),
        ("每通道块长度", "50 点"),
        ("扫描时间", "10 ms 5 ms 1 ms"),
        ("PWM", "PA8 TIM1_CH1 默认 1 kHz 50%"),
        ("串口", "USART6 PC6 TX PC7 RX 115200 8N1"),
        ("发送周期", "40 ms"),
        ("最大帧", "258 字节"),
        ("协议保护", "双字节帧头和长度校验 无 CRC 无序号 无应答"),
    ], [2.0, 4.6])

    doc.save(SYSTEM_DOC)


def build_uart_document():
    doc = Document()
    configure_document(doc, "远程数据采集系统串口发送协议设计文档")
    add_cover(
        doc,
        "远程数据采集系统串口发送协议设计文档",
        "接收端实现与联调依据",
        "接收端固件开发人员",
    )

    add_heading(doc, "接收端必须实现的内容", 1)
    add_body(doc, "接收端通过 3.3 V TTL 串口向采集端发送 A 至 H 的单字节命令，并接收以 0xAA 0x55 开头的动态长度数据帧。每帧包含固定 8 字节头部，随后按 CH1、CH2、数字组合的顺序携带已处理数据。模拟量已经换算为毫伏，数字量的三个通道压缩在一个字节中。")
    add_body(doc, "本版本不使用 CRC、帧序号、命令结束符或命令应答。接收端必须以帧头搜索、字段范围检查和数据长度公式完成同步；应用层若需要判断丢帧或校验误码，需要双方后续共同升级协议。")

    add_document_map(doc, [
        ("硬件连接", "第 1 章 电气接口与串口参数"),
        ("命令发送", "第 2 章 控制命令"),
        ("数据解析", "第 3 至第 6 章 帧格式 载荷 解码和状态机"),
        ("联调与异常恢复", "第 7 至第 9 章 时序 约束和检查表"),
    ])

    add_heading(doc, "1 电气接口与串口参数", 1)
    add_table(doc, ["项目", "采集端", "接收端要求"], [
        ("电平", "3.3 V TTL", "必须兼容 3.3 V 不可直接接 RS-232 电平"),
        ("发送引脚", "PC6 USART6_TX", "连接接收端 UART_RX"),
        ("接收引脚", "PC7 USART6_RX", "连接接收端 UART_TX"),
        ("地", "GND", "两块单片机必须共地"),
        ("串口格式", "115200 8N1", "115200 bit/s 8 数据位 无校验 1 停止位"),
        ("流控", "无", "不使用 RTS CTS"),
    ], [1.25, 2.0, 3.35])
    add_body(doc, "推荐完整连接为采集端 PC6 接接收端 RX、采集端 PC7 接接收端 TX，并连接 GND。两端不要将 TX 与 TX 直接相连。")

    add_heading(doc, "2 控制命令", 1)
    add_body(doc, "控制命令均为大写 ASCII 单字节，发送后不追加回车、换行或校验字节。采集端使用中断逐字节接收。未定义字符会被忽略。")
    add_table(doc, ["ASCII", "十六进制", "采集端动作", "说明"], [
        ("A", "0x41", "切换 CH1 发送开关", "奇数次打开 偶数次关闭"),
        ("B", "0x42", "切换 CH2 发送开关", "奇数次打开 偶数次关闭"),
        ("C", "0x43", "切换 CH3 发送开关", "奇数次打开 偶数次关闭"),
        ("D", "0x44", "切换 CH4 发送开关", "奇数次打开 偶数次关闭"),
        ("E", "0x45", "切换 CH5 发送开关", "奇数次打开 偶数次关闭"),
        ("F", "0x46", "设置扫描时间 10 ms", "50 点总时长 单点 200 μs"),
        ("G", "0x47", "设置扫描时间 5 ms", "50 点总时长 单点 100 μs"),
        ("H", "0x48", "设置扫描时间 1 ms", "50 点总时长 单点 20 μs"),
    ], [0.65, 0.9, 2.35, 2.7], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT, WD_ALIGN_PARAGRAPH.LEFT])
    add_heading(doc, "2.1 切换命令的状态管理", 2)
    add_body(doc, "A 至 E 不是带明确开或关语义的幂等命令，而是切换命令。接收端应记录自己已发送的切换次数，并把每帧的 channel_mask 作为采集端实际发送状态的权威值。若命令丢失或重复，接收端保存的预期状态可能与采集端不同；当前协议没有应答可用于自动纠正。")
    add_heading(doc, "2.2 扫描时间的含义", 2)
    add_body(doc, "F、G、H 设置的是每通道 50 点的总扫描时间，不是单点采样间隔。采集端在每个 TIM2 触发时同时完成一次 CH1 和 CH2 扫描，并读取三路数字输入。")

    add_heading(doc, "3 数据帧总览", 1)
    add_body(doc, "采集端的 TIM3 每 40 ms 设置一次发送请求。只要上一次 DMA 发送已经结束，主循环就重新按当前通道开关组帧并启动发送。即使所有通道都关闭，仍会发送一个 data_length 为 0 的 8 字节头部帧。")
    add_table(doc, ["偏移", "长度", "字段", "当前值或含义"], [
        ("0", "1", "frame_header_0", "固定 0xAA"),
        ("1", "1", "frame_header_1", "固定 0x55"),
        ("2", "1", "frame_type", "固定 0x01 表示数据帧"),
        ("3", "1", "channel_mask", "bit 0 至 bit 4 表示 CH1 至 CH5"),
        ("4", "1", "scan_time_code", "0 为 10 ms  1 为 5 ms  2 为 1 ms"),
        ("5", "1", "point_count", "固定 50"),
        ("6", "2", "data_length", "小端序 仅计算偏移 8 之后的数据"),
        ("8", "可变", "data", "按已使能通道顺序拼接"),
    ], [0.75, 0.75, 1.6, 3.5], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT, WD_ALIGN_PARAGRAPH.LEFT])
    add_code(doc, [
        "总帧长度 = 8 + data_length",
        "data_length = 100 × 模拟使能通道数 + 50 × 数字组是否存在",
        "模拟使能通道数 = CH1_enable + CH2_enable",
        "数字组是否存在 = CH3 CH4 CH5 中任一路使能时为 1，否则为 0",
    ])

    add_heading(doc, "4 channel_mask 定义", 1)
    add_table(doc, ["位", "掩码值", "通道", "置 1 的含义"], [
        ("bit 0", "0x01", "CH1", "帧内包含 50 个 CH1 毫伏值"),
        ("bit 1", "0x02", "CH2", "帧内包含 50 个 CH2 毫伏值"),
        ("bit 2", "0x04", "CH3", "数字数据字节的 bit 0 有效"),
        ("bit 3", "0x08", "CH4", "数字数据字节的 bit 1 有效"),
        ("bit 4", "0x10", "CH5", "数字数据字节的 bit 2 有效"),
        ("bit 5 至 bit 7", "0xE0", "保留", "当前必须为 0"),
    ], [0.9, 1.0, 0.85, 3.85], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])
    add_body(doc, "通道掩码只决定哪些数据被装入串口帧，不会停止采集端的 ADC 或 GPIO 采样。接收端应直接使用帧内掩码决定后续偏移，不要仅依赖自己之前发送过哪些命令。")

    add_heading(doc, "5 数据区排列与解码", 1)
    add_heading(doc, "5.1 载荷顺序", 2)
    add_numbered(doc, [
        "若 channel_mask bit 0 为 1，先放置 CH1 的 50 个 uint16_t 毫伏值，共 100 字节。",
        "若 channel_mask bit 1 为 1，随后放置 CH2 的 50 个 uint16_t 毫伏值，共 100 字节。",
        "若 bit 2 至 bit 4 中任一位为 1，最后放置 50 个数字组合字节，共 50 字节。",
    ])
    add_body(doc, "CH1 和 CH2 不启用时不会占用任何位置。数字组无论启用一个、两个还是三个数字通道，都只占 50 字节，因为三个通道共用每个采样点的同一个字节。")
    add_heading(doc, "5.2 模拟量解码", 2)
    add_body(doc, "每个模拟点按小端序发送，低字节在前、高字节在后。还原后的 uint16_t 数值单位为毫伏，正常范围为 0 至 3300。")
    add_code(doc, [
        "uint16_t value_mv = data[offset] | ((uint16_t)data[offset + 1] << 8);",
        "offset += 2;",
    ])
    add_heading(doc, "5.3 数字量解码", 2)
    add_body(doc, "每个数字数据字节对应同一采样时刻。采集端在组帧时会把未启用通道对应的位清零，因此接收端仍应先查看 channel_mask，再决定是否使用该位。")
    add_code(doc, [
        "CH3 = (digital_byte & 0x01) != 0;",
        "CH4 = (digital_byte & 0x02) != 0;",
        "CH5 = (digital_byte & 0x04) != 0;",
    ])

    add_heading(doc, "6 帧长度示例", 1)
    add_table(doc, ["已使能通道", "channel_mask", "data_length", "总帧长度", "数据排列"], [
        ("无", "0x00", "0", "8", "无数据区"),
        ("仅 CH1", "0x01", "100", "108", "CH1 100 B"),
        ("仅 CH2", "0x02", "100", "108", "CH2 100 B"),
        ("CH1 与 CH2", "0x03", "200", "208", "CH1 100 B  CH2 100 B"),
        ("仅 CH3", "0x04", "50", "58", "数字组 50 B"),
        ("CH3 至 CH5", "0x1C", "50", "58", "数字组 50 B"),
        ("CH1 与 CH3", "0x05", "150", "158", "CH1 100 B  数字组 50 B"),
        ("全部通道", "0x1F", "250", "258", "CH1 100 B  CH2 100 B  数字组 50 B"),
    ], [1.3, 1.05, 1.05, 1.0, 2.2], [WD_ALIGN_PARAGRAPH.LEFT, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])

    add_heading(doc, "7 接收端解析状态机", 1)
    add_body(doc, "建议使用持续字节流状态机，不要假设一次 UART DMA 或中断接收会恰好得到一整帧。解析器应允许帧被拆成多次接收，也应允许一次接收中包含多帧。")
    add_numbered(doc, [
        "搜索 0xAA。收到后进入等待第二帧头状态。",
        "若下一个字节为 0x55，继续收齐剩余 6 个头部字节；否则若该字节仍为 0xAA，则继续等待 0x55，否则重新搜索。",
        "检查 frame_type 是否为 0x01、channel_mask 高三位是否为 0、scan_time_code 是否为 0 至 2、point_count 是否为 50。",
        "以小端序读取 data_length，并根据 channel_mask 重新计算期望长度。两者必须完全一致，且不大于 250。",
        "继续接收 data_length 个数据字节。收齐后按 CH1、CH2、数字组的顺序解码。",
        "任一头部检查失败时，不要等待声明的长度。丢弃当前候选帧并重新搜索 0xAA 0x55。",
    ])
    add_heading(doc, "7.1 期望长度计算", 2)
    add_code(doc, [
        "expected = 0;",
        "if (mask & 0x01) expected += 100;",
        "if (mask & 0x02) expected += 100;",
        "if (mask & 0x1C) expected += 50;",
        "valid = (data_length == expected);",
    ])
    add_heading(doc, "7.2 参考解析伪代码", 2)
    add_code(doc, [
        "while (stream has bytes) {",
        "    find AA 55;",
        "    read remaining 6 header bytes;",
        "    if (!valid_header || !valid_length) resync and continue;",
        "    read data_length bytes;",
        "    offset = 0;",
        "    if (mask & 0x01) decode 50 little-endian CH1 values;",
        "    if (mask & 0x02) decode 50 little-endian CH2 values;",
        "    if (mask & 0x1C) decode 50 packed digital values;",
        "    publish one frame;",
        "}",
    ])

    add_heading(doc, "8 时序与带宽", 1)
    add_table(doc, ["项目", "数值"], [
        ("发送请求周期", "40 ms 约 25 帧每秒"),
        ("最短帧", "8 字节 所有通道关闭"),
        ("最长帧", "258 字节 所有通道打开"),
        ("最长帧线缆时间", "约 22.4 ms 115200 bit/s 8N1"),
        ("10 ms 扫描模式", "每点 200 μs 每通道 5 kS/s"),
        ("5 ms 扫描模式", "每点 100 μs 每通道 10 kS/s"),
        ("1 ms 扫描模式", "每点 20 μs 每通道 50 kS/s"),
    ], [2.15, 4.45])
    add_body(doc, "每个数据帧携带的是发送时刻之前已处理完成的最新 50 点块。40 ms 发送节拍大于三个扫描模式的块时间，因此帧与帧之间存在未发送的采样块。接收端显示波形时，应把每帧看作一段 50 点快照；不得假设两帧首尾在原始采样时间轴上连续。")
    add_body(doc, "当 TIM3 到期但 USART6 TX DMA 仍忙时，发送标志保持有效。DMA 完成后主循环会尽快发送一次最新帧，而不是排队保存每个 40 ms 发送时刻的历史帧。")

    add_heading(doc, "9 当前协议的限制与异常处理", 1)
    add_table(doc, ["限制", "接收端影响", "当前应对"], [
        ("无 CRC", "无法可靠检测载荷位错误", "校验帧头 字段范围和精确长度；异常时重新同步"),
        ("无帧序号", "无法判断丢帧或乱序", "按到达顺序显示；不要计算丢帧率"),
        ("无命令应答", "无法确认切换或扫描时间命令已执行", "以随后数据帧的 mask 和 scan_time_code 判断实际状态"),
        ("切换命令非幂等", "命令重复会再次反转状态", "避免自动重发；必要时人工发送一次纠正"),
        ("帧头可能出现在数据中", "失步后可能命中假帧头", "严格验证类型 掩码 点数 扫描码和长度公式"),
        ("快照发送", "相邻帧波形不连续", "每帧独立绘制或明确标注时间间隔"),
    ], [1.35, 2.25, 3.0])
    add_body(doc, "由于没有 CRC，合理性检查只能降低误同步概率，不能证明帧内容正确。若系统用于噪声环境、长线连接或需要可靠记录，建议后续新增 CRC16 和帧序号；该升级必须由发送端与接收端同时实施。")

    add_heading(doc, "10 接收端实现检查表", 1)
    add_bullets(doc, [
        "串口配置为 115200 8N1，无流控，使用 3.3 V TTL 并共地。",
        "接收缓存至少能容纳 258 字节完整帧，或使用可跨回调保存状态的流式解析器。",
        "先解析并验证 8 字节头，再按 data_length 接收数据区。",
        "data_length 按低字节在前读取，并与 channel_mask 推导值严格比较。",
        "模拟量以小端 uint16_t 解码，单位为毫伏，不再重复乘以 3300 除以 4095。",
        "数字组固定 50 字节，bit 0、bit 1、bit 2 分别对应 CH3、CH4、CH5。",
        "每帧以 channel_mask 和 scan_time_code 为准更新界面或状态。",
        "对失步、非法字段、超长声明和接收超时实现丢弃并重新搜索帧头。",
        "不要依赖 CRC、序号或 ACK，因为当前版本没有这些字段。",
        "不要把相邻帧拼成严格连续的原始采样流。",
    ])

    add_heading(doc, "附录 A 全通道帧偏移示例", 1)
    add_body(doc, "当 channel_mask 为 0x1F 时，帧总长为 258 字节，各区域的绝对偏移如下。")
    add_table(doc, ["绝对偏移", "长度", "内容"], [
        ("0 至 7", "8", "固定头部"),
        ("8 至 107", "100", "CH1 点 0 至点 49 每点 2 字节小端毫伏"),
        ("108 至 207", "100", "CH2 点 0 至点 49 每点 2 字节小端毫伏"),
        ("208 至 257", "50", "数字点 0 至点 49 每点 1 字节"),
    ], [1.45, 1.0, 4.15], [WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.CENTER, WD_ALIGN_PARAGRAPH.LEFT])

    add_heading(doc, "附录 B 头部字节示例", 1)
    add_body(doc, "全部通道打开、扫描时间为 10 ms 时，data_length 为 250，即 0x00FA，小端表示为 FA 00。前 8 字节如下。")
    add_code(doc, [
        "AA 55 01 1F 00 32 FA 00",
        "|  |  |  |  |  |  +----- data_length = 0x00FA = 250",
        "|  |  |  |  |  +-------- point_count = 0x32 = 50",
        "|  |  |  |  +----------- scan_time_code = 0  即 10 ms",
        "|  |  |  +-------------- channel_mask = 0x1F",
        "|  |  +----------------- frame_type = 0x01",
        "+--+-------------------- frame_header = 0xAA 0x55",
    ])

    doc.save(UART_DOC)


if __name__ == "__main__":
    build_system_document()
    build_uart_document()
    print(SYSTEM_DOC)
    print(UART_DOC)
