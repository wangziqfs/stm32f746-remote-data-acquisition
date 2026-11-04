/* 缺少页面事件抑制会导致反馈反向发送A～E；本测试必须能捕获这种回归。 */
#include "display_view.h"
#include "display_backend.h"
#include "main.h"
/* 新增保存与测量窗口接口的外部替身，按钮依然走真实通知。 */
#include "display_export.h"
#include "display_details.h"
#include "display_sd.h"
/* 页面的SD/RAM状态标签来自硬件边界替身。 */
volatile uint32_t display_sd_status, display_sd_blocks, display_sd_error;
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t tick;
static unsigned sent, used;
static uint8_t fifo[300], last_cmd;
static char text[100][100];
static unsigned state[100], enabled[100];
static int selected, dropdown_height;
static unsigned grid_x[100];
static unsigned pulse_fixture, save_requests, details_requests;
volatile uint8_t display_save_state;
volatile uint32_t display_save_count, display_save_errors, display_presented_frames;

int Display_ExportRequest(const ScopeFrame *f, uint32_t now, uint32_t presented)
{
    (void)now;
    (void)presented;
    assert(f->period_us == 20);
    save_requests++;
    display_save_state = 1;
    return 1;
}

void Display_DetailsShow(const ScopeFrame *f)
{
    assert(f);
    details_requests++;
}

void Display_DetailsUpdate(const ScopeFrame *f)
{
    (void)f;
}

void WM_InvalidateWindow(WM_HWIN w)
{
    assert(w == 1);
}

static unsigned trace_count, points[6];
static GUI_POINT xy[6][100];
static GUI_COLOR colors[6];
volatile uint32_t display_touch_errors;
volatile uint8_t display_touch_ready = 1;
static const DisplayViewIds ids = {
    {10, 11}, {20, 21, 22, 23, 24}, 25, 26, {27, 28}, {30, 31, 32, 33, 34}, 35, 36, 37, 38};

uint32_t HAL_GetTick(void)
{
    return tick;
}

int ScopeUart_Start(void)
{
    return 1;
}

int ScopeUart_Recover(void)
{
    return 0;
}

size_t ScopeUart_Read(uint8_t *out, size_t n)
{
    if (n > used)
        n = used;
    memcpy(out, fifo, n);
    memmove(fifo, fifo + n, used - n);
    used -= (unsigned)n;
    return n;
}

int ScopeUart_Send(uint8_t c)
{
    sent++;
    last_cmd = c;
    return 1;
}

void Display_Fatal(uint32_t c)
{
    (void)c;
    assert(!"unexpected GUI allocation failure");
}

static void notify(int h, int code)
{
    WM_MESSAGE m;
    memset(&m, 0, sizeof(m));
    m.hWin = 1;
    m.hWinSrc = h;
    m.MsgId = WM_NOTIFY_PARENT;
    m.Data.v = code;
    Display_ViewNotify(&m);
}

WM_HWIN WM_GetDialogItem(WM_HWIN w, int id)
{
    (void)w;
    return id;
}

int WM_GetId(WM_HWIN h)
{
    return h;
}

int WM_GetWindowSizeX(WM_HWIN h)
{
    return h == 26 ? 116 : 336;
}

int WM_GetWindowSizeY(WM_HWIN h)
{
    return h == 10 ? 140 : 68;
}

void WM_SetSize(WM_HWIN h, int w, int v)
{
    assert(h == 26 && w == 116);
    dropdown_height = v;
}

void WM_EnableWindow(WM_HWIN h)
{
    enabled[h] = 1;
}

void WM_DisableWindow(WM_HWIN h)
{
    enabled[h] = 0;
}

void TEXT_SetText(WM_HWIN h, const char *s)
{
    snprintf(text[h], 100, "%s", s);
}

void TEXT_SetFont(WM_HWIN h, const GUI_FONT *f)
{
    (void)h;
    (void)f;
}

void TEXT_SetTextColor(WM_HWIN h, GUI_COLOR c)
{
    (void)h;
    (void)c;
}

void TEXT_SetBkColor(WM_HWIN h, GUI_COLOR c)
{
    (void)h;
    (void)c;
}

void TEXT_SetTextAlign(WM_HWIN h, int a)
{
    (void)h;
    (void)a;
}

void WINDOW_SetBkColor(WM_HWIN h, GUI_COLOR c)
{
    (void)h;
    (void)c;
}

void CHECKBOX_SetFont(WM_HWIN h, const GUI_FONT *f)
{
    (void)h;
    (void)f;
}

void CHECKBOX_SetBkColor(WM_HWIN h, GUI_COLOR c)
{
    (void)h;
    (void)c;
}

void CHECKBOX_SetTextColor(WM_HWIN h, GUI_COLOR c)
{
    (void)h;
    (void)c;
}

/* 模拟真实控件在程序回填时同步通知父窗口，不能把该通知当成人的操作。 */
void CHECKBOX_SetState(WM_HWIN h, unsigned v)
{
    if (state[h] != v)
    {
        state[h] = v;
        notify(h, WM_NOTIFICATION_VALUE_CHANGED);
    }
}

void DROPDOWN_SetSel(WM_HWIN h, int v)
{
    if (selected != v)
    {
        selected = v;
        notify(h, WM_NOTIFICATION_SEL_CHANGED);
    }
}

int DROPDOWN_GetSel(WM_HWIN h)
{
    (void)h;
    return selected;
}

void DROPDOWN_SetFont(WM_HWIN h, const GUI_FONT *f)
{
    (void)h;
    (void)f;
}

int DROPDOWN_SetListHeight(WM_HWIN h, unsigned v)
{
    (void)h;
    return (int)v;
}

void BUTTON_SetFont(WM_HWIN h, const GUI_FONT *f)
{
    (void)h;
    (void)f;
}

void GRAPH_SetBorder(WM_HWIN h, unsigned l, unsigned t, unsigned r, unsigned b)
{
    (void)h;
    assert(l == 28 && t == 4 && r == 4 && b == 4);
}

GUI_COLOR GRAPH_SetColor(WM_HWIN h, GUI_COLOR c, unsigned i)
{
    (void)h;
    (void)i;
    return c;
}

unsigned GRAPH_SetGridVis(WM_HWIN h, unsigned v)
{
    (void)h;
    return v;
}

unsigned GRAPH_SetGridDistX(WM_HWIN h, unsigned v)
{
    grid_x[h] = v;
    return v;
}

unsigned GRAPH_SetGridDistY(WM_HWIN h, unsigned v)
{
    (void)h;
    return v;
}

GRAPH_DATA_Handle GRAPH_DATA_XY_Create(GUI_COLOR c, unsigned max, const GUI_POINT *p, unsigned n)
{
    (void)p;
    (void)n;
    assert(max == (trace_count < 2 ? 50u : 100u));
    trace_count++;
    colors[trace_count] = c;
    return (int)trace_count;
}

void GRAPH_AttachData(WM_HWIN h, GRAPH_DATA_Handle d)
{
    assert(h == (d <= 2 ? 10 : 11));
}

unsigned GRAPH_DATA_XY_SetPointVis(GRAPH_DATA_Handle h, unsigned v)
{
    (void)h;
    return v;
}

void GRAPH_DATA_XY_Clear(GRAPH_DATA_Handle h)
{
    points[h] = 0;
}

void GRAPH_DATA_XY_AddPoint(GRAPH_DATA_Handle h, GUI_POINT *p)
{
    assert(points[h] < 100);
    xy[h][points[h]++] = *p;
}

GRAPH_SCALE_Handle GRAPH_SCALE_Create(int p, int a, unsigned f, unsigned t)
{
    (void)p;
    (void)a;
    (void)f;
    (void)t;
    return 1;
}

float GRAPH_SCALE_SetFactor(GRAPH_SCALE_Handle h, float v)
{
    (void)h;
    return v;
}

int GRAPH_SCALE_SetNumDecs(GRAPH_SCALE_Handle h, int v)
{
    (void)h;
    return v;
}

GUI_COLOR GRAPH_SCALE_SetTextColor(GRAPH_SCALE_Handle h, GUI_COLOR v)
{
    (void)h;
    return v;
}

const GUI_FONT *GRAPH_SCALE_SetFont(GRAPH_SCALE_Handle h, const GUI_FONT *f)
{
    (void)h;
    return f;
}

void GRAPH_AttachScale(WM_HWIN h, GRAPH_SCALE_Handle s)
{
    (void)h;
    (void)s;
}

static void frame(unsigned mask, unsigned scan)
{
    unsigned k = 8, ch, i;
    fifo[0] = 0xaa;
    fifo[1] = 0x55;
    fifo[2] = 1;
    fifo[3] = (uint8_t)mask;
    fifo[4] = (uint8_t)scan;
    fifo[5] = 50;
    for (ch = 0; ch < 2; ch++)
        if (mask & (1u << ch))
            for (i = 0; i < 50; i++)
            {
                unsigned mv = (pulse_fixture ? ((i / 5) & 1) : (i & 1)) ? 3300 : 0;
                fifo[k++] = (uint8_t)mv;
                fifo[k++] = (uint8_t)(mv >> 8);
            }
    if (mask & 28)
        for (i = 0; i < 50; i++)
            fifo[k++] =
                (uint8_t)((pulse_fixture ? ((i / 5) & 1) : (i & 1)) ? ((mask >> 2) & 7) : 0);
    fifo[6] = (uint8_t)(k - 8);
    fifo[7] = 0;
    used = k;
    Display_BackendPoll();
}

int main(void)
{
    unsigned i;
    assert(Display_BackendInit());
    Display_ViewInit(1, &ids);
    assert(!strcmp(text[25], "NO LINK"));
    assert(!enabled[35]);
    assert(dropdown_height == 24);
    /* 50点是一格，禁止继续画出十个等大的时间主格。 */
    assert(grid_x[10] == 303 && grid_x[11] == 303);
    frame(31, 2);
    assert(strstr(text[36], "0..1ms=1div") && strstr(text[36], "20us/pt"));
    assert(sent == 0 && trace_count == 5 && enabled[35] && selected == 2);
    assert(colors[1] == GUI_YELLOW && colors[2] == GUI_CYAN && colors[3] == GUI_GREEN &&
           colors[4] == GUI_MAGENTA && colors[5] == GUI_ORANGE);
    assert(points[1] == 50 && points[2] == 50 && points[3] == 99 && points[4] == 99 &&
           points[5] == 99);
    assert(xy[1][0].y == 0 && xy[1][1].y == 131 && xy[1][49].x == 296);
    assert(xy[3][0].y == 42 && xy[3][2].y == 56 && xy[4][0].y == 22 && xy[5][0].y == 2);
    assert(xy[3][1].x == xy[3][2].x && xy[3][1].y == 42);
    assert(strstr(text[27], "3.30V"));
    /* 100us脉冲由连续5个20us样本构成，在一个303像素主格中约占30像素，三路与模拟对齐。 */
    pulse_fixture = 1;
    frame(31, 2);
    pulse_fixture = 0;
    assert(xy[1][4].y == 0 && xy[1][5].y == 131);
    for (i = 3; i <= 5; i++)
    {
        assert(xy[i][10].x == 30 && xy[i][20].x == 60);
        assert(xy[i][10].y > xy[i][20].y);
        assert(xy[i][10].x == xy[1][5].x);
    }
    /* 新增两按钮必须单次释放触发；保存冻结期间拒绝控制命令，图例展示真实测频。 */
    assert(strstr(text[20], "5.00kHz") && strstr(text[22], "5.00kHz"));
    notify(37, WM_NOTIFICATION_CLICKED);
    notify(37, WM_NOTIFICATION_RELEASED);
    notify(37, WM_NOTIFICATION_RELEASED);
    assert(details_requests == 1);
    notify(38, WM_NOTIFICATION_CLICKED);
    notify(38, WM_NOTIFICATION_MOVED_OUT);
    notify(38, WM_NOTIFICATION_RELEASED);
    assert(save_requests == 0);
    notify(38, WM_NOTIFICATION_CLICKED);
    notify(38, WM_NOTIFICATION_RELEASED);
    notify(38, WM_NOTIFICATION_RELEASED);
    assert(save_requests == 1);
    notify(35, WM_NOTIFICATION_CLICKED);
    notify(35, WM_NOTIFICATION_RELEASED);
    Display_BackendPoll();
    assert(sent == 0);
    display_save_state = 0;
    /* 来自真实复选框值变化只发一次A，反馈再回填不能形成第二次发送。 */
    CHECKBOX_SetState(30, 0);
    Display_BackendPoll();
    assert(sent == 1 && last_cmd == 'A' && !enabled[35]);
    frame(30, 2);
    Display_BackendPoll();
    assert(sent == 1 && points[1] == 0 && state[30] == 0 && enabled[35]);
    DROPDOWN_SetSel(26, 0);
    Display_BackendPoll();
    assert(sent == 2 && last_cmd == 'F');
    frame(30, 0);
    assert(sent == 2 && selected == 0);
    assert(strstr(text[36], "0..10ms=1div") && strstr(text[36], "200us/pt"));
    /* 长按只有释放时发I；重复释放及移出取消都不能追加命令。 */
    notify(35, WM_NOTIFICATION_CLICKED);
    for (i = 0; i < 8; i++)
        Display_BackendPoll();
    assert(sent == 2);
    notify(35, WM_NOTIFICATION_RELEASED);
    Display_BackendPoll();
    assert(sent == 3 && last_cmd == 'I');
    notify(35, WM_NOTIFICATION_RELEASED);
    Display_BackendPoll();
    assert(sent == 3);
    notify(35, WM_NOTIFICATION_CLICKED);
    notify(35, WM_NOTIFICATION_MOVED_OUT);
    notify(35, WM_NOTIFICATION_RELEASED);
    Display_BackendPoll();
    assert(sent == 3);
    frame(0, 0);
    assert(!strcmp(text[25], "LIVE") && enabled[35]);
    for (i = 1; i <= 5; i++)
        assert(points[i] == 0);
    tick = 1001;
    Display_BackendPoll();
    assert(!strcmp(text[25], "NO LINK") && !enabled[35]);
    notify(35, WM_NOTIFICATION_CLICKED);
    notify(35, WM_NOTIFICATION_RELEASED);
    Display_BackendPoll();
    assert(sent == 3);
    frame(31, 1);
    assert(selected == 1 && enabled[35] && sent == 3);
    assert(strstr(text[36], "0..5ms=1div") && strstr(text[36], "100us/pt"));
    tick = 2002;
    Display_BackendPoll();
    for (i = 1; i <= 5; i++)
        assert(points[i] == 0);
    puts(
        "PASS view: two real graphs, 5 colors, shared sample coordinates, digital lanes, feedback suppression, one-shot events, offline/all-off/reconnect");
    return 0;
}
