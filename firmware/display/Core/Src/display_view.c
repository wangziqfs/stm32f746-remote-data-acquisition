/* 两个原生emWin GRAPH显示真实50点数据；页面布局仍由GUIBuilder管理。 */
#include "display_view.h"
#include "display_backend.h"
#include "display_board.h"
#include "main.h"
#include <stdio.h>
#include <string.h>
/* 提高题测量、详情和同帧导出，保持原有两图。 */
#include "scope_measure.h"
#include "display_details.h"
#include "display_export.h"
/* 底部明确本次保存是持久SD还是RAM备用，不能让用户误认已经落卡。 */
#include "display_sd.h"
extern volatile uint32_t display_presented_frames;
static ScopeFrame shown_frame;
static uint8_t measure_armed, save_armed;

static WM_HWIN root;
static DisplayViewIds controls;
static GRAPH_DATA_Handle traces[5];
static uint8_t ready, syncing, pwm_armed;
static uint32_t last_received;
static int last_live;
/* 诊断计数只记录接受的用户动作与真正绘制的新帧，不产生模拟输入。 */
volatile uint32_t display_view_events, display_view_frames;
/* 颜色与发送板实际页面一致：CH1黄、CH2青、D1绿、D2品红、D3橙。 */
static const GUI_COLOR channel_color[5] = {GUI_YELLOW, GUI_CYAN, GUI_GREEN, GUI_MAGENTA,
                                           GUI_ORANGE};

static WM_HWIN item(int id)
{
    return WM_GetDialogItem(root, id);
}

/* 两图使用相同的左右边距，保证模拟与数字样本在同一水平位置。 */
static void configure_graph(WM_HWIN graph, int digital)
{
    GRAPH_SetBorder(graph, 28, 4, 4, 4);
    GRAPH_SetColor(graph, GUI_BLACK, GRAPH_CI_BK);
    GRAPH_SetColor(graph, GUI_BLACK, GRAPH_CI_BORDER);
    GRAPH_SetColor(graph, GUI_DARKGRAY, GRAPH_CI_GRID);
    /* 一帧50点就是一个时间主格；主格跨越绘图区，避免把1ms档错误分成十个0.1ms主格。 */
    GRAPH_SetGridDistX(graph, (unsigned)(WM_GetWindowSizeX(graph) - 33));
    GRAPH_SetGridDistY(graph, digital ? 20u : 40u);
    GRAPH_SetGridVis(graph, 1);
}

/* 只在收到新帧或链路状态改变时重建曲线；断线及关闭通道立即清除旧线。 */
static void draw_frame(const ScopeModel *model, int live)
{
    unsigned ch, sample;
    GUI_POINT point;
    for (ch = 0; ch < 5; ch++)
    {
        WM_HWIN graph = item(controls.graph[ch < 2 ? 0 : 1]);
        int width = WM_GetWindowSizeX(graph) - 32;
        int height = WM_GetWindowSizeY(graph) - 8;
        GRAPH_DATA_XY_Clear(traces[ch]);
        if (!live || !(model->frame.config.mask & (1u << ch)))
            continue;
        for (sample = 0; sample < SCOPE_POINTS; sample++)
        {
            /* 第49点位于窗口的98%，不把最后一个点拉伸成窗口终点。 */
            point.x = (I16)Scope_SampleX(sample, 0, width);
            if (ch < 2)
            {
                /* 发送端已经换算为毫伏；按0..3300mV映射，不重复做ADC换算。 */
                point.y = (I16)((uint32_t)model->frame.analog[ch][sample] * (unsigned)(height - 1) /
                                3300u);
            }
            else
            {
                unsigned lane = ch - 2;
                int lane_height = height / 3;
                int low = (2 - (int)lane) * lane_height + 2;
                int amplitude = lane_height - 6;
                /* D1在上、D2居中、D3在下；每个新X先保持前一电平，再垂直跳变。 */
                if (sample)
                {
                    point.y =
                        (I16)(low +
                              ((model->frame.digital[sample - 1] & (1u << lane)) ? amplitude : 0));
                    GRAPH_DATA_XY_AddPoint(traces[ch], &point);
                }
                point.y =
                    (I16)(low + ((model->frame.digital[sample] & (1u << lane)) ? amplitude : 0));
            }
            GRAPH_DATA_XY_AddPoint(traces[ch], &point);
        }
    }
    if (live)
        display_view_frames++;
}

/* 强定义覆盖后台弱钩子；所有控件访问仍在唯一GUI任务中完成。 */
void Display_OnModel(const ScopeModel *model, uint32_t now)
{
    unsigned ch;
    ScopeMeasurements measurements;
    int live, enabled;
    uint16_t span;
    char line[96];
    /* 保存期间固定画面及其配置，后台仍接收新帧，结束后一次刷新到最新状态。 */
    if (!ready || display_save_state)
        return;
    live = Scope_IsLive(model, now);
    enabled = live && model->known && !model->pending;
    span = model->have_frame ? model->frame.config.timebase_us : 10000;
    Scope_Measure(&model->frame, &measurements);
    Display_DetailsUpdate(live ? &model->frame : NULL);
    syncing = 1;
    /* 程序回填会同步触发VALUE_CHANGED/SEL_CHANGED，syncing必须覆盖整个回填过程。 */
    TEXT_SetText(item(controls.status),
                 !live ? "NO LINK"
                       : (model->pending ? "SET WAIT" : (model->uncertain ? "CHECK" : "LIVE")));
    TEXT_SetTextColor(item(controls.status), live ? GUI_DARKGREEN : GUI_RED);
    DROPDOWN_SetSel(item(controls.time), span == 10000 ? 0 : (span == 5000 ? 1 : 2));
    for (ch = 0; ch < 5; ch++)
    {
        CHECKBOX_SetState(item(controls.check[ch]),
                          (model->have_frame && (model->frame.config.mask & (1u << ch))) ? 1u : 0u);
        if (enabled)
            WM_EnableWindow(item(controls.check[ch]));
        else
            WM_DisableWindow(item(controls.check[ch]));
    }
    if (enabled)
    {
        WM_EnableWindow(item(controls.time));
        WM_EnableWindow(item(controls.pwm));
    }
    else
    {
        WM_DisableWindow(item(controls.time));
        WM_DisableWindow(item(controls.pwm));
        pwm_armed = 0;
    }
    /* 主图图例展示频率摘要，完整读数在MEAS窗口；无足够边沿时明确显示--。 */
    for (ch = 0; ch < 5; ch++)
    {
        char freq[24];
        uint32_t mhz = ch < 2 ? measurements.analog[ch].frequency_millihz
                              : measurements.digital[ch - 2].frequency_millihz;
        if (!live || !mhz)
            snprintf(freq, sizeof(freq), "--");
        else if (mhz >= 1000000u)
            snprintf(freq, sizeof(freq), "%lu.%02lukHz", (unsigned long)(mhz / 1000000u),
                     (unsigned long)(mhz % 1000000u / 10000u));
        else
            snprintf(freq, sizeof(freq), "%lu.%02luHz", (unsigned long)(mhz / 1000u),
                     (unsigned long)(mhz % 1000u / 10u));
        snprintf(line, sizeof(line), ch < 2 ? "CH%u %s" : "D%u %s", ch < 2 ? ch + 1 : ch - 1, freq);
        TEXT_SetText(item(controls.legend[ch]), line);
    }
    if (live && model->frame.config.mask)
    {
        WM_EnableWindow(item(controls.measure));
        WM_EnableWindow(item(controls.save));
    }
    else
    {
        WM_DisableWindow(item(controls.measure));
        WM_DisableWindow(item(controls.save));
        measure_armed = save_armed = 0;
    }
    for (ch = 0; ch < 2; ch++)
    {
        if (live && (model->frame.config.mask & (1u << ch)))
        {
            uint16_t vpp = Scope_PeakToPeak(model->frame.analog[ch]);
            snprintf(line, sizeof(line), "CH%u Vpp:%u.%02uV", ch + 1, vpp / 1000,
                     (vpp % 1000) / 10);
        }
        else
            snprintf(line, sizeof(line), "CH%u Vpp: --", ch + 1);
        TEXT_SetText(item(controls.vpp[ch]), line);
    }
    /* I没有频率回读，只提示命令发出；不能把点击次数显示成已确认的频率。 */
    snprintf(line, sizeof(line), "0..%ums=1div | 50pt/div | %uus/pt%s%s", span / 1000, span / 50,
             !live ? " | OFFLINE"
                   : (model->pwm_notice == 1 ? " | I SENT"
                                             : (model->pwm_notice == 2 ? " | I FAIL" : "")),
             display_touch_ready ? "" : " | TOUCH WAIT");
    /* S编号只表示文件已在RAM中保存，不表示电脑已连接或已经复制。 */
    if (display_save_count)
    {
        size_t used = strlen(line);
        snprintf(line + used, sizeof(line) - used, " | S%lu", (unsigned long)display_save_count);
    }
    if (display_save_errors)
    {
        size_t used = strlen(line);
        snprintf(line + used, sizeof(line) - used, " | SAVE ERR");
    }
    {
        size_t used = strlen(line);
        snprintf(line + used, sizeof(line) - used, display_sd_status == 4 ? " | SD" : " | RAM");
    }
    TEXT_SetText(item(controls.footer), line);
    if (last_received != model->received || last_live != live)
    {
        draw_frame(model, live);
        if (live)
            shown_frame = model->frame;
        last_received = model->received;
        last_live = live;
    }
    syncing = 0;
}

/* 保留用户两图坐标，仅配置原生控件外观和5个XY数据对象。 */
void Display_ViewInit(WM_HWIN window, const DisplayViewIds *ids)
{
    unsigned ch;
    GRAPH_SCALE_Handle scale;
    root = window;
    controls = *ids;
    ready = 0;
    syncing = 1;
    pwm_armed = 0;
    display_view_events = 0;
    display_view_frames = 0;
    last_received = UINT32_MAX;
    last_live = -1;
    WINDOW_SetBkColor(root, GUI_LIGHTGRAY);
    configure_graph(item(controls.graph[0]), 0);
    configure_graph(item(controls.graph[1]), 1);
    for (ch = 0; ch < 5; ch++)
    {
        traces[ch] = GRAPH_DATA_XY_Create(channel_color[ch], ch < 2 ? 50u : 100u, 0, 0);
        if (!traces[ch])
        {
            Display_Fatal(0x303);
            return;
        }
        GRAPH_DATA_XY_SetPointVis(traces[ch], 0);
        GRAPH_AttachData(item(controls.graph[ch < 2 ? 0 : 1]), traces[ch]);
        /* 黄/青色在浅底上难辨认，图例及通道文字统一使用黑底同色。 */
        TEXT_SetFont(item(controls.legend[ch]), GUI_FONT_13_ASCII);
        TEXT_SetBkColor(item(controls.legend[ch]), GUI_BLACK);
        TEXT_SetTextColor(item(controls.legend[ch]), channel_color[ch]);
        CHECKBOX_SetFont(item(controls.check[ch]), GUI_FONT_13_ASCII);
        CHECKBOX_SetBkColor(item(controls.check[ch]), GUI_BLACK);
        CHECKBOX_SetTextColor(item(controls.check[ch]), channel_color[ch]);
    }
    /* 电压刻度和曲线映射共用实际绘图区高度，最上方对应3.3V。 */
    scale = GRAPH_SCALE_Create(27, GUI_TA_RIGHT, GRAPH_SCALE_CF_VERTICAL, 40);
    if (!scale)
    {
        Display_Fatal(0x303);
        return;
    }
    GRAPH_SCALE_SetFactor(scale, 3.3f / (float)(WM_GetWindowSizeY(item(controls.graph[0])) - 9));
    GRAPH_SCALE_SetNumDecs(scale, 1);
    GRAPH_SCALE_SetTextColor(scale, GUI_WHITE);
    GRAPH_SCALE_SetFont(scale, GUI_FONT_13_ASCII);
    GRAPH_AttachScale(item(controls.graph[0]), scale);
    TEXT_SetText(item(controls.legend[0]), "CH1  0..3.3V");
    TEXT_SetText(item(controls.legend[1]), "CH2  0..3.3V");
    TEXT_SetFont(item(controls.status), GUI_FONT_16_ASCII);
    TEXT_SetFont(item(controls.vpp[0]), GUI_FONT_13_ASCII);
    TEXT_SetFont(item(controls.vpp[1]), GUI_FONT_13_ASCII);
    TEXT_SetFont(item(controls.footer), GUI_FONT_13_ASCII);
    TEXT_SetBkColor(item(controls.vpp[0]), GUI_BLACK);
    TEXT_SetBkColor(item(controls.vpp[1]), GUI_BLACK);
    TEXT_SetTextColor(item(controls.vpp[0]), channel_color[0]);
    TEXT_SetTextColor(item(controls.vpp[1]), channel_color[1]);
    DROPDOWN_SetFont(item(controls.time), GUI_FONT_16_ASCII);
    /* GUIBuilder按字体自动存为18像素，运行时扩大到24像素触摸区域，不改变用户X/Y。 */
    WM_SetSize(item(controls.time), WM_GetWindowSizeX(item(controls.time)), 24);
    DROPDOWN_SetListHeight(item(controls.time), 72);
    BUTTON_SetFont(item(controls.pwm), GUI_FONT_13_ASCII);
    /* 新增按钮沿用同一字号，与GUIBuilder表中的坐标一致。 */
    BUTTON_SetFont(item(controls.measure), GUI_FONT_13_ASCII);
    BUTTON_SetFont(item(controls.save), GUI_FONT_13_ASCII);
    measure_armed = save_armed = 0;
    syncing = 0;
    ready = 1;
    Display_OnModel(Display_GetModel(), HAL_GetTick());
}

/* 只接受对应的真实通知，按下/长按不发送PWM，移出取消，释放最多发送一次。 */
void Display_ViewNotify(WM_MESSAGE *message)
{
    int id, code, accepted = 0;
    unsigned ch;
    const ScopeModel *model;
    if (!ready || syncing || message->MsgId != WM_NOTIFY_PARENT || message->hWin != root)
        return;
    id = WM_GetId(message->hWinSrc);
    code = message->Data.v;
    model = Display_GetModel();
    /* 冻结期间拒绝所有动作，重复释放、长按和移出不产生重复文件。 */
    if (display_save_state)
    {
        pwm_armed = measure_armed = save_armed = 0;
        return;
    }
    if (id == controls.measure || id == controls.save)
    {
        uint8_t *armed = id == controls.measure ? &measure_armed : &save_armed;
        if (code == WM_NOTIFICATION_CLICKED)
        {
            *armed = (uint8_t)(Scope_IsLive(model, HAL_GetTick()) && model->frame.config.mask &&
                               !model->pending);
            return;
        }
        if (code == WM_NOTIFICATION_MOVED_OUT)
        {
            *armed = 0;
            return;
        }
        if (code == WM_NOTIFICATION_RELEASED && *armed)
        {
            *armed = 0;
            if (!Scope_IsLive(model, HAL_GetTick()))
                return;
            if (id == controls.measure)
                Display_DetailsShow(&shown_frame);
            else if (Display_ExportRequest(&shown_frame, HAL_GetTick(), display_presented_frames))
            {
                /* 整窗重绘确保下一次前台交换对应冻结帧，截图不会取到按下中的按钮。 */
                /* 冻结期间禁用控件，避免触摸改变勾选外观而截图中的状态与CSV不一致。 */
                unsigned c;
                for (c = 0; c < 5; c++)
                    WM_DisableWindow(item(controls.check[c]));
                WM_DisableWindow(item(controls.time));
                WM_DisableWindow(item(controls.pwm));
                WM_DisableWindow(item(controls.measure));
                WM_DisableWindow(item(controls.save));
                TEXT_SetText(item(controls.footer), "Saving snapshot... UART reception continues");
                WM_InvalidateWindow(root);
            }
        }
        return;
    }
    if (id == controls.pwm && code == WM_NOTIFICATION_CLICKED)
    {
        pwm_armed =
            (uint8_t)(model->known && !model->pending && Scope_IsLive(model, HAL_GetTick()));
        return;
    }
    if (id == controls.pwm && code == WM_NOTIFICATION_MOVED_OUT)
    {
        pwm_armed = 0;
        return;
    }
    if (id == controls.pwm && code == WM_NOTIFICATION_RELEASED)
    {
        if (pwm_armed)
        {
            pwm_armed = 0;
            accepted = Display_Action(SCOPE_ACTION_PWM);
        }
    }
    else if (id == controls.time && code == WM_NOTIFICATION_SEL_CHANGED)
    {
        int selection = DROPDOWN_GetSel(item(controls.time));
        if (selection >= 0 && selection < 3)
            accepted = Display_SelectTime(selection == 0 ? 10000 : (selection == 1 ? 5000 : 1000));
    }
    else if (code == WM_NOTIFICATION_VALUE_CHANGED)
    {
        for (ch = 0; ch < 5; ch++)
            if (id == controls.check[ch])
            {
                accepted = Display_Action((int)ch + 1);
                break;
            }
    }
    else
        return;
    if (accepted)
        display_view_events++;
    /* 操作后立即锁定/回填，拒绝的离线点击也恢复到发送端最后实际配置。 */
    Display_OnModel(Display_GetModel(), HAL_GetTick());
}
