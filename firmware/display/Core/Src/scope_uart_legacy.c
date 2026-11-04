/* 旧HAL没有ReceiveToIdle接口；用循环DMA、IDLE、HT、TC共同触发NDTR消费。 */
#include "scope_uart_legacy.h"
#include "main.h"
#include <string.h>
extern UART_HandleTypeDef huart6;
extern DMA_HandleTypeDef hdma_usart6_rx;
#define DMA_BYTES 8192u
#define RING_BYTES 16384u
/* DMA1/2不能访问DTCM；ICF将此不初始化段放在0x20040000专用SRAM。 */
#pragma data_alignment = 32
#pragma location = ".scope_dma"
static uint8_t dma_bytes[DMA_BYTES];
static uint8_t ring_bytes[RING_BYTES];
static volatile uint32_t produced, consumed;
static volatile uint8_t restart_rx;
static uint16_t last_position;
volatile uint32_t scope_uart_errors;

/* 实际NDTR才是生产进度。重复或乱序事件只唤醒，不用事件类型推算数据长度。 */
static void collect(void)
{
    uint32_t remaining, position, count, i, write_at, read_at;
    if (restart_rx)
        return;
    remaining = __HAL_DMA_GET_COUNTER(&hdma_usart6_rx);
    if (remaining > DMA_BYTES)
    {
        scope_uart_errors++;
        restart_rx = 1;
        return;
    }
    position = (DMA_BYTES - remaining) % DMA_BYTES;
    count = (position + DMA_BYTES - last_position) % DMA_BYTES;
    if (!count)
        return;
    /* 分别采集两个volatile计数，明确读取顺序，避免IAR的未定义顺序警告。 */
    write_at = produced;
    read_at = consumed;
    if (write_at - read_at + count > RING_BYTES)
    {
        scope_uart_errors++;
        restart_rx = 1;
        return;
    }
    for (i = 0; i < count; i++)
        ring_bytes[(produced + i) & (RING_BYTES - 1u)] = dma_bytes[(last_position + i) % DMA_BYTES];
    last_position = (uint16_t)position;
    __DMB();
    produced += count;
}

/* 每次启动先清游标，旧SRAM内容不会被空IDLE误当新包；保留HT中断以及时处理连续字节流。 */
static int start_dma(void)
{
    last_position = 0;
    /* 发送板可能一直在发；启动/恢复时丢弃RDR中的旧半帧字节，降低DMAR开启前再次溢出的窗口。 */
    __HAL_UART_SEND_REQ(&huart6, UART_RXDATA_FLUSH_REQUEST);
    /* 旧HAL在DMAR之前先开启错误中断，必须先清上电残留PE/FE/NE/ORE，不能仅清IDLE。 */
    __HAL_UART_CLEAR_FLAG(&huart6,
                          UART_CLEAR_PEF | UART_CLEAR_FEF | UART_CLEAR_NEF | UART_CLEAR_OREF);
    __HAL_UART_CLEAR_IDLEFLAG(&huart6);
    if (HAL_UART_Receive_DMA(&huart6, dma_bytes, DMA_BYTES) != HAL_OK)
        return 0;
    __HAL_UART_ENABLE_IT(&huart6, UART_IT_IDLE);
    return 1;
}

int ScopeUart_Start(void)
{
    produced = consumed = 0;
    restart_rx = 0;
    scope_uart_errors = 0;
    return start_dma();
}

/* F7通过ICR清IDLE，不读取RDR消耗有效数据。只处理真正启用且到来的IDLE。 */
void ScopeUart_IdleIRQ(void)
{
    if (__HAL_UART_GET_FLAG(&huart6, UART_FLAG_IDLE) &&
        __HAL_UART_GET_IT_SOURCE(&huart6, UART_IT_IDLE))
    {
        __HAL_UART_CLEAR_IDLEFLAG(&huart6);
        collect();
    }
}

void HAL_UART_RxHalfCpltCallback(UART_HandleTypeDef *h)
{
    if (h == &huart6)
        collect();
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
    if (h == &huart6)
        collect();
}

/* 出错后由任务恢复；不在中断中阻塞中止DMA，不继续发布不可信字节。 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)
{
    if (h == &huart6)
    {
        scope_uart_errors++;
        restart_rx = 1;
    }
}

int ScopeUart_Recover(void)
{
    uint32_t saved;
    if (!restart_rx)
        return 0;
    __HAL_UART_DISABLE_IT(&huart6, UART_IT_IDLE);
    HAL_UART_AbortReceive(&huart6);
    saved = __get_PRIMASK();
    __disable_irq();
    produced = consumed = 0;
    restart_rx = 0;
    __set_PRIMASK(saved);
    if (!start_dma())
        restart_rx = 1;
    return 1;
}

/* 任务拷贝已发布字节后才推进消费者，避免ISR覆盖尚未读取的数据。 */
size_t ScopeUart_Read(uint8_t *out, size_t capacity)
{
    uint32_t write_at, read_at;
    size_t count, i;
    read_at = consumed;
    write_at = produced;
    count = (size_t)(write_at - read_at);
    if (count > capacity)
        count = capacity;
    __DMB();
    for (i = 0; i < count; i++)
        out[i] = ring_bytes[(consumed + i) & (RING_BYTES - 1u)];
    __DMB();
    consumed += (uint32_t)count;
    return count;
}

/* 配置切换是事件，一次只发一个字节；上层消费后不得自动重发。 */
int ScopeUart_Send(uint8_t command)
{
    return HAL_UART_Transmit(&huart6, &command, 1, 10) == HAL_OK;
}
