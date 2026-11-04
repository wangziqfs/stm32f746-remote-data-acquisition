/* 执行实际旧HAL接收适配，验证空闲/半满/全满、回绕、错误与不重放。 */
#include "main.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../Core/Src/scope_uart_legacy.c"
static DMA_Stream_TypeDef stream;
DMA_HandleTypeDef hdma_usart6_rx = {&stream};
UART_HandleTypeDef huart6 = {&hdma_usart6_rx, 0, 0};
unsigned scope_stale_errors = 15;
unsigned scope_flushes;
static unsigned starts;
static int send_ok = 1;

int HAL_UART_Receive_DMA(UART_HandleTypeDef *h, uint8_t *p, uint16_t n)
{
    assert(h == &huart6 && p == dma_bytes && n == 8192);
    assert(scope_stale_errors == 0);
    stream.NDTR = n;
    starts++;
    return 0;
}

int HAL_UART_AbortReceive(UART_HandleTypeDef *h)
{
    assert(h == &huart6);
    return 0;
}

int HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *p, uint16_t n, uint32_t t)
{
    assert(h == &huart6 && n == 1 && *p == 'I' && t == 10);
    return send_ok ? 0 : 1;
}

static void idle(unsigned remaining)
{
    stream.NDTR = remaining;
    huart6.idle = 1;
    ScopeUart_IdleIRQ();
    assert(!huart6.idle);
}

int main(void)
{
    uint8_t out[8192];
    unsigned i;
    assert(ScopeUart_Start());
    assert(scope_flushes == 1);
    for (i = 0; i < 8192; i++)
        dma_bytes[i] = (uint8_t)i;
    idle(8192);
    assert(ScopeUart_Read(out, sizeof out) == 0);
    idle(8184);
    assert(ScopeUart_Read(out, 3) == 3 && out[2] == 2);
    assert(ScopeUart_Read(out, sizeof out) == 5 && out[0] == 3);
    HAL_UART_RxHalfCpltCallback(&huart6);
    HAL_UART_RxCpltCallback(&huart6);
    assert(ScopeUart_Read(out, sizeof out) == 0);
    idle(4096);
    assert(ScopeUart_Read(out, sizeof out) == 4088 && out[0] == 8);
    idle(0);
    assert(ScopeUart_Read(out, sizeof out) == 4096);
    idle(8192);
    assert(!ScopeUart_Read(out, sizeof out));
    idle(2);
    assert(ScopeUart_Read(out, sizeof out) == 8190);
    idle(8188);
    assert(ScopeUart_Read(out, sizeof out) == 6 && out[0] == 254 && out[1] == 255 && out[2] == 0);
    assert(ScopeUart_Start());
    for (i = 0; i < 5; i++)
        idle(i % 2 ? 8192 : 4096);
    assert(scope_uart_errors == 1 && restart_rx);
    assert(ScopeUart_Recover() && !restart_rx && produced == 0 && consumed == 0);
    idle(8192);
    assert(!ScopeUart_Read(out, sizeof out));
    HAL_UART_ErrorCallback(&huart6);
    assert(ScopeUart_Recover());
    assert(starts >= 3);
    idle(8184);
    assert(ScopeUart_Read(out, sizeof out) == 8);
    assert(ScopeUart_Send('I'));
    send_ok = 0;
    assert(!ScopeUart_Send('I'));
    puts(
        "PASS legacy UART: NDTR, empty/duplicate HT/TC/IDLE, wrap, overflow, recovery, one-byte TX");
    return 0;
}
