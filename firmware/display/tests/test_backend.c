/* 执行真实后台和协议核心，验证分段收帧、在线门控、一次命令与恢复取消。 */
#include "main.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../Core/Src/display_backend.c"
static uint32_t tick;
static uint8_t fifo[300];
static size_t used;
static unsigned sent;
static uint8_t last_cmd;
static int recover;

uint32_t HAL_GetTick(void)
{
    return tick;
}

int ScopeUart_Start(void)
{
    return 1;
}

size_t ScopeUart_Read(uint8_t *out, size_t n)
{
    if (n > used)
        n = used;
    memcpy(out, fifo, n);
    memmove(fifo, fifo + n, used - n);
    used -= n;
    return n;
}

int ScopeUart_Recover(void)
{
    int v = recover;
    recover = 0;
    if (v)
        used = 0;
    return v;
}

int ScopeUart_Send(uint8_t c)
{
    last_cmd = c;
    sent++;
    return 1;
}

static void frame(unsigned mask, unsigned scan)
{
    unsigned j, k = 8;
    fifo[0] = 0xaa;
    fifo[1] = 0x55;
    fifo[2] = 1;
    fifo[3] = (uint8_t)mask;
    fifo[4] = (uint8_t)scan;
    fifo[5] = 50;
    for (j = 0; j < 2; j++)
        if (mask & (1u << j))
        {
            unsigned x;
            for (x = 0; x < 50; x++)
            {
                fifo[k++] = 0xe8;
                fifo[k++] = 3;
            }
        }
    if (mask & 28u)
    {
        for (j = 0; j < 50; j++)
            fifo[k++] = (uint8_t)((mask >> 2) & 7u);
    }
    fifo[6] = (uint8_t)(k - 8);
    fifo[7] = (uint8_t)((k - 8) >> 8);
    used = k;
}

int main(void)
{
    assert(Display_BackendInit());
    assert(!Display_Action(7));
    assert(!Display_SelectTime(1000));
    frame(0, 0);
    used = 3;
    Display_BackendPoll();
    assert(!Display_GetModel()->known);
    fifo[0] = 0;
    fifo[1] = 0;
    fifo[2] = 50;
    fifo[3] = 0;
    fifo[4] = 0;
    used = 5;
    Display_BackendPoll();
    assert(Display_GetModel()->known && Display_GetModel()->frame.config.mask == 0);
    assert(Display_Action(1));
    Display_BackendPoll();
    assert(sent == 1 && last_cmd == 'A');
    Display_BackendPoll();
    assert(sent == 1);
    frame(1, 0);
    Display_BackendPoll();
    assert(!Display_GetModel()->pending);
    assert(Display_SelectTime(1000));
    Display_BackendPoll();
    assert(sent == 2 && last_cmd == 'H');
    frame(1, 2);
    Display_BackendPoll();
    assert(Display_GetModel()->frame.period_us == 20);
    assert(Display_Action(7));
    Display_BackendPoll();
    assert(sent == 3 && last_cmd == 'I' && !Display_GetModel()->pending);
    Display_BackendPoll();
    assert(sent == 3);
    assert(Display_Action(2));
    recover = 1;
    Display_BackendPoll();
    assert(sent == 3 && !Display_GetModel()->known && !Display_GetModel()->pending);
    frame(31, 2);
    Display_BackendPoll();
    assert(Display_GetModel()->known);
    tick = 1001;
    Display_BackendPoll();
    assert(!Display_GetModel()->known && !Display_Action(7));
    puts(
        "PASS backend: fragmented frames, real feedback, one-byte commands, offline guard and recovery cancellation");
    return 0;
}
