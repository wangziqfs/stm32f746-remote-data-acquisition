/* 独立于页面ID的真实协议后台；保留用户GUIBuilder窗口，不生成假数据。 */
#include "display_backend.h"
#include "scope_uart_legacy.h"
#include "main.h"
ScopeModel display_model;
static ScopeParser parser;
static uint8_t input[256], changed;
volatile uint32_t display_stage, display_send_failures;

/* 只有整帧校验成功才更新在线状态与实际通道配置。 */
static void received(void *context, const uint8_t *packet, size_t size)
{
    if (Scope_Accept((ScopeModel *)context, packet, size, HAL_GetTick()))
        changed = 1;
}

int Display_BackendInit(void)
{
    display_stage = 1;
    display_send_failures = 0;
    Scope_ModelInit(&display_model);
    Scope_ParserInit(&parser, received, &display_model);
    if (!ScopeUart_Start())
        return 0;
    changed = 1;
    display_stage = 2;
    return 1;
}

/* 默认钩子不绘图；用户编辑完界面后，再绑定GRAPH、复选框、状态文字等控件。 */
#if defined(__GNUC__)
#define DISPLAY_WEAK __attribute__((weak))
#else
#define DISPLAY_WEAK __weak
#endif
DISPLAY_WEAK void Display_OnModel(const ScopeModel *model, uint32_t now)
{
    (void)model;
    (void)now;
}

const ScopeModel *Display_GetModel(void)
{
    return &display_model;
}

int Display_Action(int action)
{
    return Scope_Action(&display_model, action, HAL_GetTick());
}

int Display_SelectTime(uint16_t microseconds)
{
    return Scope_SelectTime(&display_model, microseconds, HAL_GetTick());
}

/* IRQ只搬字节；解析、链路超时、控件动作和发送都在此单任务轮询内串行执行。 */
void Display_BackendPoll(void)
{
    unsigned batches;
    size_t n;
    uint8_t command;
    uint32_t now;
    int ok;
    if (ScopeUart_Recover())
    {
        Scope_ParserReset(&parser);
        display_model.have_frame = 0;
        display_model.known = 0;
        display_model.pending = 0;
        display_model.queued = 0;
        display_model.command_sent = 0;
        changed = 1;
    }
    for (batches = 0; batches < 64; batches++)
    {
        n = ScopeUart_Read(input, sizeof(input));
        if (!n)
            break;
        Scope_ParserFeedAt(&parser, input, n, HAL_GetTick());
    }
    now = HAL_GetTick();
    if (Scope_ParserExpire(&parser, now) || Scope_ModelTick(&display_model, now))
        changed = 1;
    /* A～E与I是切换事件；消费后登记结果，不因超时自动重发。 */
    if (Scope_NextCommand(&display_model, &command))
    {
        ok = ScopeUart_Send(command);
        Scope_CommandSent(&display_model, ok, HAL_GetTick());
        if (!ok)
            display_send_failures++;
        changed = 1;
    }
    if (changed)
    {
        changed = 0;
        Display_OnModel(&display_model, now);
    }
}
