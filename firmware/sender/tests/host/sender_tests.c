#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "function.h"
#include "send_uart.h"
#include "main.h"
DMA_HandleTypeDef dma = {200, HAL_DMA_STATE_READY}, txdma = {0, HAL_DMA_STATE_READY};
ADC_HandleTypeDef hadc3 = {ADC3, &dma};
TIM_HandleTypeDef htim1 = {TIM1, 999, 0, 500}, htim2 = {TIM2, 199, 0, 0},
                  htim3 = {TIM3, 39999, 0, 0};
UART_HandleTypeDef huart6 = {USART6, 0, &txdma};
TestDWT test_dwt;
TestCoreDebug test_core_debug;
uint32_t SystemCoreClock = 216000000;
static uint32_t tick, primask;
static int tx_calls, rx_calls, abort_calls, adc_starts, gpio_bits = 5;
static int counter_reads, overwrite_after_read;
static int tx_active, inject_rx_arm;
static HAL_StatusTypeDef dma_abort_result = HAL_OK;
static HAL_StatusTypeDef dma_init_result = HAL_OK;
static HAL_StatusTypeDef tx_result = HAL_OK, rx_result = HAL_OK, adc_result = HAL_OK;
static uint8_t sent[258];
static uint16_t sent_length;
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *h);
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *h);
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *h);
void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *h);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h);
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *h);

/* Baseline fallback lets the RED run exercise old sources, not fail linking. */
__attribute__((weak)) void HAL_UART_ErrorCallback(UART_HandleTypeDef *h)
{
    (void)h;
}

__attribute__((weak)) void Acquisition_start(void)
{
    HAL_ADC_Start_DMA(&hadc3, (uint32_t *)ADC_buffer, ADC_BUFFER_SIZE);
}

uint32_t __get_PRIMASK(void)
{
    return primask;
}

void __disable_irq(void)
{
    primask = 1;
}

void __set_PRIMASK(uint32_t v)
{
    primask = v;
}

void __DMB(void)
{
}

uint32_t test_dma_counter(DMA_HandleTypeDef *h)
{
    counter_reads++;
    if (overwrite_after_read && counter_reads == overwrite_after_read)
        h->ndtr = 200;
    return h->ndtr;
}

HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *h)
{
    (void)h;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *h)
{
    (void)h;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_GenerateEvent(TIM_HandleTypeDef *h, uint32_t e)
{
    (void)h;
    (void)e;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *h, uint32_t c)
{
    (void)h;
    (void)c;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *h, uint32_t c)
{
    (void)h;
    (void)c;
    return HAL_OK;
}

HAL_DMA_StateTypeDef HAL_DMA_GetState(DMA_HandleTypeDef *h)
{
    return h->State;
}

HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *h)
{
    abort_calls++;
    h->State = dma_abort_result == HAL_OK ? HAL_DMA_STATE_READY : HAL_DMA_STATE_TIMEOUT;
    return dma_abort_result;
}

HAL_StatusTypeDef HAL_DMA_Init(DMA_HandleTypeDef *h)
{
    if (dma_init_result == HAL_OK)
        h->State = HAL_DMA_STATE_READY;
    return dma_init_result;
}

HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef *h)
{
    return h->DMA_Handle->State == HAL_DMA_STATE_BUSY ? HAL_DMA_Abort(h->DMA_Handle) : HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef *h, uint32_t *p, uint32_t n)
{
    (void)p;
    adc_starts++;
    if (adc_result != HAL_OK)
        return adc_result;
    if (h->DMA_Handle->State != HAL_DMA_STATE_READY)
        return HAL_BUSY;
    h->DMA_Handle->State = HAL_DMA_STATE_BUSY;
    h->DMA_Handle->ndtr = n;
    return HAL_OK;
}

int HAL_GPIO_ReadPin(void *p, uint16_t pin)
{
    (void)p;
    return (pin == 8 ? gpio_bits & 1 : pin == 4 ? gpio_bits & 2 : gpio_bits & 4) != 0;
}

HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h, uint8_t *p, uint16_t n)
{
    (void)p;
    (void)n;
    rx_calls++;
    if (rx_result == HAL_OK)
        h->ErrorCode = 0;
    if (inject_rx_arm)
    {
        inject_rx_arm = 0;
        rx_result = HAL_BUSY;
        UART_rx_data = 'A';
        HAL_UART_RxCpltCallback(h);
        rx_result = HAL_OK;
    }
    return rx_result;
}

HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *h, uint8_t *p, uint16_t n)
{
    tx_calls++;
    memcpy(sent, p, n);
    sent_length = n;
    if (tx_result != HAL_OK)
        return tx_result;
    if (h->hdmatx->State != HAL_DMA_STATE_READY)
        return HAL_BUSY;
    h->hdmatx->State = HAL_DMA_STATE_BUSY;
    tx_active = 1;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_Abort(UART_HandleTypeDef *h)
{
    h->ErrorCode = 0;
    return HAL_UART_AbortTransmit(h);
}

HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *h)
{
    (void)h;
    abort_calls++;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *h)
{
    abort_calls++;
    if (tx_active)
    {
        tx_active = 0;
        if (h->hdmatx->State == HAL_DMA_STATE_BUSY)
            return HAL_DMA_Abort(h->hdmatx);
    }
    return HAL_OK;
}

uint32_t HAL_GetTick(void)
{
    return tick;
}

#define CHECK(c, m)                                                                                \
    do                                                                                             \
    {                                                                                              \
        if (!(c))                                                                                  \
        {                                                                                          \
            fprintf(stderr, "FAIL %s: %s (line %d)\n", name, m, __LINE__);                         \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static void command(char c)
{
    UART_rx_data = (uint8_t)c;
    HAL_UART_RxCpltCallback(&huart6);
}

static void main_step(void)
{
    CH1_process();
    CH2_process();
    digital_data_process();
    Send_uart_process();
}

static void samples(int half, uint16_t a, uint16_t b, int bits)
{
    unsigned base = (unsigned)half * 100;
    gpio_bits = bits;
    for (unsigned i = 0; i < 50; i++)
    {
        test_dwt.CYCCNT += (htim2.arr + 1U) * 216U;
        dma.ndtr = 200 - base - i * 2;
        HAL_TIM_PeriodElapsedCallback(&htim2);
        ADC_buffer[base + i * 2] = a;
        ADC_buffer[base + i * 2 + 1] = b;
    }
    dma.ndtr = half ? 200 : 100;
}

static void block(int half, uint16_t a, uint16_t b, int bits)
{
    samples(half, a, b, bits);
    if (half)
        HAL_ADC_ConvCpltCallback(&hadc3);
    else
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
}

static void send_tick(void)
{
    HAL_TIM_PeriodElapsedCallback(&htim3);
    main_step();
}

static void tx_complete(void)
{
    txdma.State = HAL_DMA_STATE_READY;
    tx_active = 0;
    HAL_UART_TxCpltCallback(&huart6);
}

int main(int argc, char **argv)
{
    const char *name = argc > 1 ? argv[1] : "";
    Acquisition_start();
    Send_uart_start();
    if (!strcmp(name, "default_status"))
    {
        send_tick();
        CHECK(tx_calls == 1 && sent_length == 8 && sent[0] == 170 && sent[1] == 85 &&
                  sent[2] == 1 && sent[3] == 0 && sent[4] == 0 && sent[5] == 50 && sent[6] == 0 &&
                  sent[7] == 0,
              "channels OFF must emit exact 8-byte status before first capture");
        CHECK(htim1.arr == 999, "default PWM remains 1000Hz");
    }
    else if (!strcmp(name, "queue"))
    {
        command('A');
        command('I');
        CHECK(channel_enable[0] == 0 && htim1.arr == 999,
              "RX interrupt must queue, not mutate channel/PWM");
        main_step();
        CHECK(channel_enable[0] == 1 && htim1.arr == 499, "main must apply queued commands once");
        main_step();
        CHECK(channel_enable[0] == 1 && htim1.arr == 499, "commands must not replay");
    }
    else if (!strcmp(name, "scan"))
    {
        Tx_command_process('A');
        block(0, 4095, 0, 5);
        main_step();
        send_tick();
        CHECK(sent_length == 108 && sent[4] == 0 && sent[8] == 0xe4 && sent[9] == 0x0c,
              "baseline 10ms mV frame");
        tx_complete();
        Tx_command_process('H');
        send_tick();
        CHECK(tx_calls == 1, "scan change must suppress old window until a complete fresh block");
        block(0, 2048, 1024, 3);
        send_tick();
        CHECK(tx_calls == 2 && sent[4] == 2 && sent[8] == 0x72 && sent[9] == 0x06,
              "fresh 1ms block and scan tag must agree");
    }
    else if (!strcmp(name, "coherent"))
    {
        for (char c = 'A'; c <= 'E'; c++)
            Tx_command_process(c);
        block(0, 4095, 0, 5);
        /* DMA now owns half0 after wrapping; main must use boundary snapshot. */
        for (unsigned i = 0; i < 100; i++)
            ADC_buffer[i] = 1234;
        memset(CH3_buffer, 0, sizeof CH3_buffer);
        memset(CH4_buffer, 0, sizeof CH4_buffer);
        memset(CH5_buffer, 0, sizeof CH5_buffer);
        main_step();
        send_tick();
        CHECK(sent_length == 258 && sent[3] == 31 && sent[6] == 250,
              "all channels retain exact wire payload");
        for (unsigned i = 0; i < 50; i++)
            CHECK(sent[8 + 2 * i] == 0xe4 && sent[9 + 2 * i] == 0x0c && sent[108 + 2 * i] == 0 &&
                      sent[109 + 2 * i] == 0 && sent[208 + i] == 5,
                  "analog/digital must come from same completed half");
    }
    else if (!strcmp(name, "varying_samples"))
    {
        for (char c = 'A'; c <= 'E'; c++)
            Tx_command_process(c);
        for (unsigned half = 0; half < 2; half++)
        {
            for (unsigned i = 0; i < 50; i++)
            {
                unsigned base = half * 100 + i * 2;
                test_dwt.CYCCNT += (htim2.arr + 1U) * 216U;
                dma.ndtr = 200 - base;
                gpio_bits = (int)((i + half * 3) % 8);
                HAL_TIM_PeriodElapsedCallback(&htim2);
                ADC_buffer[base] = (uint16_t)((i * 83 + half * 17) % 4096);
                ADC_buffer[base + 1] = (uint16_t)(4095 - i * 61 - half * 29);
            }
            dma.ndtr = half ? 200 : 100;
            if (half)
                HAL_ADC_ConvCpltCallback(&hadc3);
            else
                HAL_ADC_ConvHalfCpltCallback(&hadc3);
            main_step();
            send_tick();
            CHECK(sent_length == 258, "varying sample frame must contain all streams");
            for (unsigned i = 0; i < 50; i++)
            {
                unsigned a = ((i * 83 + half * 17) % 4096) * 3300U / 4095U;
                unsigned b = (4095 - i * 61 - half * 29) * 3300U / 4095U;
                CHECK(
                    (unsigned)(sent[8 + 2 * i] | sent[9 + 2 * i] << 8) == a &&
                        (unsigned)(sent[108 + 2 * i] | sent[109 + 2 * i] << 8) == b &&
                        sent[208 + i] == (i + half * 3) % 8,
                    "each index, both DMA halves and digital tail bytes must survive aligned copies");
            }
            tx_complete();
        }
    }
    else if (!strcmp(name, "ownership"))
    {
        Tx_command_process('A');
        block(0, 4095, 0, 5);
        main_step();
        /* Simulate a delayed half callback while DMA already writes half0. */
        dma.ndtr = 180;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        main_step();
        send_tick();
        CHECK(tx_calls == 0,
              "unsafe/delayed callback must invalidate publication and resynchronize");
    }
    else if (!strcmp(name, "rx_error"))
    {
        command('A');
        main_step();
        huart6.ErrorCode = 8;
        HAL_UART_ErrorCallback(&huart6);
        main_step();
        CHECK(abort_calls > 0 && rx_calls >= 3, "RX error must abort/rearm in main");
        CHECK(channel_enable[0] == 1, "recovery must not replay last toggle");
    }
    else if (!strcmp(name, "tx_error"))
    {
        block(0, 0, 0, 0);
        send_tick();
        CHECK(ready_flag.Tx_ready == 0, "DMA owns active frame");
        huart6.ErrorCode = HAL_UART_ERROR_DMA;
        HAL_UART_ErrorCallback(&huart6);
        main_step();
        CHECK(ready_flag.Tx_ready == 1 && abort_calls > 0, "DMA error must release TX after abort");
        send_tick();
        CHECK(tx_calls == 2, "next 40ms snapshot sends after recovery");
    }
    else if (!strcmp(name, "tx_busy"))
    {
        block(0, 0, 0, 0);
        tx_result = HAL_BUSY;
        send_tick();
        main_step();
        CHECK(ready_flag.Tx_ready == 1 && abort_calls > 0,
              "failed DMA start must recover HAL ownership");
        tx_result = HAL_OK;
        send_tick();
        CHECK(tx_calls == 2, "next tick must start once, no immediate retry");
    }
    else if (!strcmp(name, "tx_timeout"))
    {
        block(0, 0, 0, 0);
        send_tick();
        tick = 101;
        main_step();
        CHECK(ready_flag.Tx_ready == 1 && abort_calls > 0,
              "lost completion must not stick TX forever");
    }
    else if (!strcmp(name, "rx_start"))
    {
        rx_result = HAL_BUSY;
        command('A');
        rx_result = HAL_OK;
        main_step();
        CHECK(rx_calls >= 3 && channel_enable[0] == 1,
              "failed RX rearm must retry without duplicating command");
    }
    else if (!strcmp(name, "bad_rx"))
    {
        huart6.ErrorCode = 8;
        command('I');
        HAL_UART_ErrorCallback(&huart6);
        main_step();
        CHECK(htim1.arr == 999, "RX completion carrying UART error must not enqueue a PWM event");
        command('A');
        main_step();
        CHECK(channel_enable[0] == 1, "valid commands work after error recovery");
    }
    else if (!strcmp(name, "dma_busy"))
    {
        block(0, 0, 0, 0);
        txdma.State = HAL_DMA_STATE_BUSY;
        send_tick();
        main_step();
        send_tick();
        CHECK(!ready_flag.Tx_ready && txdma.State == HAL_DMA_STATE_BUSY,
              "DMA busy without UART DMAT must recover and start next snapshot");
        CHECK(uart_transport_errors == 1, "recovered start must not fail again");
    }
    else if (!strcmp(name, "rx_arm_race"))
    {
        rx_result = HAL_BUSY;
        command('B');
        rx_result = HAL_OK;
        inject_rx_arm = 1;
        main_step();
        int before = rx_calls;
        main_step();
        CHECK(rx_calls > before && channel_enable[0] == 1 && channel_enable[1] == 1,
              "ISR rearm failure during main rearm must remain pending");
    }
    else if (!strcmp(name, "generation"))
    {
        block(0, 0, 0, 0);
        main_step();
        uint32_t first = acquisition_generation;
        Tx_command_process('H');
        block(0, 4095, 0, 1);
        main_step();
        CHECK(acquisition_generation > first,
              "new scan must publish a distinguishable newer block generation");
    }
    else if (!strcmp(name, "second_half"))
    {
        for (char c = 'A'; c <= 'E'; c++)
            Tx_command_process(c);
        block(0, 4095, 0, 5);
        block(1, 0, 4095, 2);
        main_step();
        send_tick();
        for (unsigned i = 0; i < 50; i++)
            CHECK(sent[8 + 2 * i] == 0 && sent[9 + 2 * i] == 0 && sent[108 + 2 * i] == 0xe4 &&
                      sent[109 + 2 * i] == 0x0c && sent[208 + i] == 2,
                  "newest half must supply all streams together");
    }
    else if (!strcmp(name, "copy_cross"))
    {
        Tx_command_process('A');
        samples(0, 4095, 0, 5);
        overwrite_after_read = counter_reads + 2;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0 && acquisition_dropped_blocks == 1,
              "DMA ownership changing during copy must discard the whole block");
    }
    else if (!strcmp(name, "delayed_half"))
    {
        Tx_command_process('A');
        samples(0, 4095, 0, 5);
        dma.ndtr = 180;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0 && acquisition_dropped_blocks == 1,
              "expected callback on overwritten half must be rejected by NDTR");
    }
    else if (!strcmp(name, "missing_digital"))
    {
        Tx_command_process('A');
        dma.ndtr = 100;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0, "ADC half without matching digital boundary cannot publish");
        block(0, 4095, 0, 5);
        send_tick();
        CHECK(tx_calls == 1, "alignment fault restarts both streams coherently");
    }
    else if (!strcmp(name, "timer_missed"))
    {
        Tx_command_process('A');
        block(0, 4095, 0, 5);
        main_step();
        dma.ndtr = 94;
        HAL_TIM_PeriodElapsedCallback(&htim2);
        send_tick();
        CHECK(tx_calls == 0 && acquisition_dropped_blocks == 1,
              "missed TIM2 update must not shift digital samples into another ADC window");
    }
    else if (!strcmp(name, "missed_boundary"))
    {
        Tx_command_process('A');
        for (unsigned i = 0; i < 49; i++)
        {
            test_dwt.CYCCNT += 43200;
            dma.ndtr = 200 - i * 2;
            gpio_bits = 0;
            HAL_TIM_PeriodElapsedCallback(&htim2);
            ADC_buffer[i * 2] = 0;
            ADC_buffer[i * 2 + 1] = 0;
        }
        /* Update50 completes ADC, but both TIM2 and HT IRQ are delayed.
         * On update51 TIM2 wins IRQ ordering and must not call GPIO51 sample50. */
        test_dwt.CYCCNT += 2U * 43200U;
        ADC_buffer[98] = 0;
        ADC_buffer[99] = 0;
        dma.ndtr = 100;
        gpio_bits = 7;
        HAL_TIM_PeriodElapsedCallback(&htim2);
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0 && acquisition_dropped_blocks > 0,
              "missed boundary must not publish GPIO51 alongside ADC1-50");
    }
    else if (!strcmp(name, "missed_wrap"))
    {
        Tx_command_process('A');
        for (unsigned i = 0; i < 49; i++)
        {
            test_dwt.CYCCNT += 43200;
            dma.ndtr = 200 - i * 2;
            gpio_bits = 0;
            HAL_TIM_PeriodElapsedCallback(&htim2);
            ADC_buffer[i * 2] = 0;
            ADC_buffer[i * 2 + 1] = 0;
        }
        /* A whole circular buffer aliases NDTR. Independent elapsed cycles
         * must reject GPIO from a later epoch even when DMA position matches. */
        test_dwt.CYCCNT += 101U * 43200U;
        dma.ndtr = 102;
        gpio_bits = 7;
        HAL_TIM_PeriodElapsedCallback(&htim2);
        dma.ndtr = 100;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0 && acquisition_dropped_blocks > 0,
              "whole-buffer delay must not alias NDTR and mix sample epochs");
    }
    else if (!strcmp(name, "late_current"))
    {
        Tx_command_process('A');
        Tx_command_process('H');
        for (unsigned i = 0; i < 50; i++)
        {
            test_dwt.CYCCNT = (i + 1U) * 4320U + 1512U; /* 7us late, still update i */
            dma.ndtr = 200 - i * 2 - 2;
            gpio_bits = 5;
            ADC_buffer[i * 2] = 4095;
            ADC_buffer[i * 2 + 1] = 0;
            HAL_TIM_PeriodElapsedCallback(&htim2);
        }
        dma.ndtr = 100;
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 1 && !acquisition_dropped_blocks,
              "completed current ADC pair must not be mistaken for a missed update");
    }
    else if (!strcmp(name, "late_then_missed"))
    {
        Tx_command_process('A');
        Tx_command_process('H');
        for (unsigned i = 0; i < 49; i++)
        {
            test_dwt.CYCCNT = (i + 1U) * 4320U + 4104U; /* 19us late, but same event */
            dma.ndtr = 200 - i * 2 - 2;
            gpio_bits = 0;
            HAL_TIM_PeriodElapsedCallback(&htim2);
            ADC_buffer[i * 2] = 0;
            ADC_buffer[i * 2 + 1] = 0;
        }
        CHECK(!acquisition_dropped_blocks,
              "bounded late callbacks must remain in their own sample epoch");
        test_dwt.CYCCNT = 51U * 4320U;
        dma.ndtr = 100;
        gpio_bits = 7;
        HAL_TIM_PeriodElapsedCallback(&htim2);
        HAL_ADC_ConvHalfCpltCallback(&hadc3);
        send_tick();
        CHECK(!tx_calls && acquisition_dropped_blocks > 0,
              "previous ISR lateness must not hide the missed absolute update50");
    }
    else if (!strcmp(name, "adc_start"))
    {
        Tx_command_process('A');
        adc_result = HAL_BUSY;
        Tx_command_process('H');
        send_tick();
        CHECK(tx_calls == 0, "failed ADC start must suppress frames");
        adc_result = HAL_OK;
        main_step();
        block(0, 4095, 0, 5);
        send_tick();
        CHECK(tx_calls == 1 && sent[4] == 2, "main retries ADC start and preserves requested scan");
    }
    else if (!strcmp(name, "adc_error"))
    {
        Tx_command_process('A');
        block(0, 0, 0, 0);
        main_step();
        HAL_ADC_ErrorCallback(&hadc3);
        send_tick();
        CHECK(tx_calls == 0, "ADC error invalidates old window");
        block(0, 4095, 0, 5);
        send_tick();
        CHECK(tx_calls == 1, "ADC error can recover without reset");
    }
    else if (!strcmp(name, "tx_immutable"))
    {
        Tx_command_process('A');
        block(0, 4095, 0, 5);
        send_tick();
        uint8_t active[258];
        memcpy(active, UART_tx_buffer, sizeof active);
        uint16_t len = UART_tx_length;
        command('A');
        main_step();
        block(1, 0, 4095, 2);
        send_tick();
        Send_uart_frame_build();
        CHECK(UART_tx_length == len && !memcmp(active, UART_tx_buffer, sizeof active) &&
                  tx_calls == 1,
              "configuration/sample changes cannot rewrite DMA-owned TX bytes");
        tx_complete();
        send_tick();
        CHECK(tx_calls == 2 && sent_length == 8 && sent[3] == 0,
              "next snapshot uses new config after completion");
    }
    else if (!strcmp(name, "abort_timeout"))
    {
        block(0, 0, 0, 0);
        command('I');
        send_tick();
        tick = 101;
        dma_abort_result = HAL_TIMEOUT;
        dma_init_result = HAL_TIMEOUT;
        main_step();
        CHECK(!ready_flag.Tx_ready, "failed DMA abort must retain TX ownership");
        send_tick();
        CHECK(!ready_flag.Tx_ready && tx_calls == 1, "failed re-init must not release DMA buffer");
        dma_init_result = HAL_OK;
        dma_abort_result = HAL_OK;
        main_step();
        CHECK(tx_calls == 2 && htim1.arr == 499,
              "DMA recovers after stop is possible without replaying I");
    }
    else if (!strcmp(name, "all_masks"))
    {
        block(0, 4095, 2048, 7);
        main_step();
        for (unsigned scan = 0; scan < 3; scan++)
        {
            if (scan)
            {
                Tx_command_process(scan == 1 ? 'G' : 'H');
                block(0, 4095, 2048, 7);
                main_step();
            }
            for (unsigned mask = 0; mask < 32; mask++)
            {
                for (unsigned ch = 0; ch < 5; ch++)
                    if (channel_enable[ch] != ((mask >> ch) & 1))
                        Tx_command_process((uint8_t)('A' + ch));
                Send_uart_frame_build();
                unsigned payload =
                    ((mask & 1) ? 100 : 0) + ((mask & 2) ? 100 : 0) + ((mask & 28) ? 50 : 0);
                CHECK(UART_tx_length == 8 + payload && UART_tx_buffer[0] == 170 &&
                          UART_tx_buffer[1] == 85 && UART_tx_buffer[2] == 1 &&
                          UART_tx_buffer[3] == mask && UART_tx_buffer[4] == scan &&
                          UART_tx_buffer[5] == 50 && UART_tx_buffer[6] == payload &&
                          UART_tx_buffer[7] == 0,
                      "96 scan/mask frames preserve protocol");
            }
        }
    }
    else if (!strcmp(name, "pwm"))
    {
        const unsigned arr[] = {499, 199, 99, 9999, 1999, 999};
        for (unsigned i = 0; i < 6; i++)
        {
            command('I');
            main_step();
            CHECK(htim1.arr == arr[i], "I six-frequency cycle starts at 1000Hz");
        }
    }
    else if (!strcmp(name, "overflow"))
    {
        for (unsigned i = 0; i < 100; i++)
            command('I');
        CHECK(htim1.arr == 999, "overflow cannot execute ISR commands");
        main_step();
        unsigned saved = htim1.arr;
        main_step();
        CHECK(htim1.arr == saved, "overflow cannot replay dropped commands");
        command('A');
        main_step();
        CHECK(channel_enable[0] == 1, "queue remains usable after overflow");
    }
    else
        return 2;
    printf("PASS %s\n", name);
    return 0;
}
