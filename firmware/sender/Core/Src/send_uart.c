#include "send_uart.h"
#include "function.h"
#include "main.h"

extern UART_HandleTypeDef huart6;

Command_count command_count = {.pwm_count = 2}; /* 初始第2挡：1000 Hz */
uint32_t pwm_frequency[6] = {100, 500, 1000, 2000, 5000, 10000};

uint8_t channel_enable[UART_CHANNEL_COUNT]; //使能掩码数组

uint8_t UART_scan_time_code = UART_SCAN_TIME_10MS;

uint8_t UART_rx_data;

uint8_t UART_tx_buffer[UART_TX_BUFFER_SIZE];
uint16_t UART_tx_length;

/* One ISR producer, one main consumer. Full queue drops the newest command;
 * A-E/I are events and are never replayed during transport recovery. */
#define COMMAND_QUEUE_SIZE 32U
#define TX_TIMEOUT_MS 100U
static uint8_t command_queue[COMMAND_QUEUE_SIZE];
static volatile uint8_t command_head, command_tail;
static volatile uint8_t rx_rearm_pending, uart_error_pending, tx_recovery;
static uint32_t tx_started;
volatile uint32_t uart_command_drops;
volatile uint32_t uart_transport_errors;

static void receive_arm(void)
{
    /* HAL enables RX interrupts before returning. Preserve a rearm failure
   * reported by a completion ISR that interrupts this main-context call. */
    rx_rearm_pending = 0;
    if (HAL_UART_Receive_IT(&huart6, &UART_rx_data, 1) != HAL_OK)
        rx_rearm_pending = 1;
}

static void uart_service(void)
{
    if (uart_error_pending)
    {
        uart_error_pending = 0;
        if (HAL_UART_Abort(&huart6) != HAL_OK)
        {
            uart_error_pending = 1;
            return;
        }
        if (Sender_dma_prepare(huart6.hdmatx) != HAL_OK)
        {
            uart_error_pending = 1;
            return;
        }
        ready_flag.Tx_ready = 1;
        tx_recovery = 0;
        rx_rearm_pending = 1;
    }
    if (!ready_flag.Tx_ready && (uint32_t)(HAL_GetTick() - tx_started) >= TX_TIMEOUT_MS)
        tx_recovery = 1;
    if (tx_recovery)
    {
        if (HAL_UART_AbortTransmit(&huart6) != HAL_OK)
            return;
        if (Sender_dma_prepare(huart6.hdmatx) != HAL_OK)
            return;
        tx_recovery = 0;
        ready_flag.Tx_ready = 1;
    }
    if (rx_rearm_pending)
    {
        receive_arm();
        if (rx_rearm_pending)
            HAL_UART_AbortReceive(&huart6);
    }
}

static void commands_process(void)
{
    uint8_t stop = command_head;
    while (command_tail != stop)
    {
        uint8_t command = command_queue[command_tail];
        __DMB();
        command_tail = (command_tail + 1U) % COMMAND_QUEUE_SIZE;
        Tx_command_process(command);
    }
}

void uart_data_16to8(uint16_t *index, uint16_t data)
{
    UART_tx_buffer[*index] = (uint8_t)(data & 0xFF);
    (*index)++;
    UART_tx_buffer[*index] = (uint8_t)(data >> 8);
    (*index)++;
}

void Tx_command_process(uint8_t command)
{
    switch (command)
    {
        /* A：打开或关闭CH1数据发送 */
        case 'A':
            command_count.CH1_count++;
            channel_enable[0] = command_count.CH1_count % 2;
            break;

        /* B：打开或关闭CH2数据发送 */
        case 'B':
            command_count.CH2_count++;
            channel_enable[1] = command_count.CH2_count % 2;
            break;

        /* C：打开或关闭CH3数据发送 */
        case 'C':
            command_count.CH3_count++;
            channel_enable[2] = command_count.CH3_count % 2;
            break;

        /* D：打开或关闭CH4数据发送 */
        case 'D':
            command_count.CH4_count++;
            channel_enable[3] = command_count.CH4_count % 2;
            break;

        /* E：打开或关闭CH5数据发送 */
        case 'E':
            command_count.CH5_count++;
            channel_enable[4] = command_count.CH5_count % 2;
            break;

        /* F：设置扫描时间为10ms */
        case 'F':
            UART_scan_time_code = UART_SCAN_TIME_10MS;
            set_scan_time(SCAN_TIME_10MS);
            break;

        /* G：设置扫描时间为5ms */
        case 'G':
            UART_scan_time_code = UART_SCAN_TIME_5MS;
            set_scan_time(SCAN_TIME_5MS);
            break;

        /* H：设置扫描时间为1ms */
        case 'H':
            UART_scan_time_code = UART_SCAN_TIME_1MS;
            set_scan_time(SCAN_TIME_1MS);
            break;

        /* I：循环切换 PWM 频率：100、500、1000、2000、5000、10000 Hz */
        case 'I':
        {
            command_count.pwm_count = (command_count.pwm_count + 1) % 6;
            PWM_set_frequency(pwm_frequency[command_count.pwm_count]);
            break;
        }

        default:
            break;
    }
}

//构建数据帧
void Send_uart_frame_build(void)
{
    uint16_t index = 0;

    uint16_t data_start = 8;
    uint16_t data_length;

    uint8_t channel_mask = 0; //使能通道掩码

    uint8_t digital_mask;

    /* Main is the only writer of channel configuration and converted samples.
   * An RX interrupt during this function can enqueue, never alter this frame.
   * Keep the DMA-owned TX buffer immutable until completion/abort. */
    if (!ready_flag.Tx_ready || tx_recovery || uart_error_pending)
        return;

    //生成使能通道掩码
    for (uint32_t channel = 0; channel < UART_CHANNEL_COUNT; channel++)
    {
        if (channel_enable[channel] != 0)
        {
            channel_mask |= (uint8_t)(1 << channel);
        }
    }
    if (channel_mask && !Acquisition_frame_ready())
    {
        UART_tx_length = 0;
        return;
    }

    UART_tx_buffer[index++] = UART_FRAME_HEADER_0;
    UART_tx_buffer[index++] = UART_FRAME_HEADER_1;
    UART_tx_buffer[index++] = UART_FRAME_TYPE_DATA;

    UART_tx_buffer[index++] = channel_mask;
    /* A mask-zero status has no waveform to mislabel and remains available
   * during startup/recovery. Data-bearing frames carry the block's scan tag. */
    UART_tx_buffer[index++] = channel_mask ? Acquisition_scan_code() : UART_scan_time_code;
    UART_tx_buffer[index++] = ADC_CHANNEL_BUFFER_SIZE;

    //预留出数据长度的位置
    UART_tx_buffer[index++] = 0;
    UART_tx_buffer[index++] = 0;

    if ((channel_mask & 1U) != 0)
    {
        for (uint32_t i = 0; i < ADC_CHANNEL_BUFFER_SIZE; i++)
        {
            uart_data_16to8(&index, CH1_data[i]);
        }
    }

    if ((channel_mask & 2U) != 0)
    {
        for (uint32_t i = 0; i < ADC_CHANNEL_BUFFER_SIZE; i++)
        {
            uart_data_16to8(&index, CH2_data[i]);
        }
    }

    //生成数字信号通道掩码
    digital_mask = (channel_mask >> 2) & 7U;

    if (digital_mask != 0)
    {
        for (uint32_t i = 0; i < ADC_CHANNEL_BUFFER_SIZE; i++)
        {
            UART_tx_buffer[index++] = digital_data[i] & digital_mask;
        }
    }

    data_length = index - data_start; //帧中数据的长度

    UART_tx_buffer[6] = (uint8_t)(data_length & 0xFF);
    UART_tx_buffer[7] = (uint8_t)(data_length >> 8);

    UART_tx_length = index; //数据帧的长度
}

void Send_uart_start(void)
{
    receive_arm();
}

void Send_uart_process(void)
{
    uart_service();
    commands_process();
    Acquisition_process();
    if (uart_error_pending || tx_recovery)
        return;
    //串口达到发送时间
    if (ready_flag.uart_send_ready == 0)
    {
        return;
    }

    //串口空闲
    if (ready_flag.Tx_ready == 0)
    {
        return;
    }

    ready_flag.uart_send_ready = 0;

    Send_uart_frame_build();
    if (UART_tx_length == 0)
        return;
    /* Mark ownership before HAL enables interrupts: a fast completion callback
   * must not be overwritten by a later assignment to Tx_ready. */
    ready_flag.Tx_ready = 0;
    tx_started = HAL_GetTick();
    if (HAL_UART_Transmit_DMA(&huart6, UART_tx_buffer, UART_tx_length) != HAL_OK)
    {
        ready_flag.Tx_ready = 1;
        tx_recovery = 1;
        uart_transport_errors++;
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6)
    {
        /* This HAL invokes RxCplt before ErrorCallback for RXNE plus ORE/FE/NE.
     * Do not execute that possibly corrupted byte or rearm here: Receive_IT
     * clears ErrorCode and could hide the pending HAL error path itself. */
        if (huart->ErrorCode != HAL_UART_ERROR_NONE || uart_error_pending)
        {
            uart_error_pending = 1;
            rx_rearm_pending = 1;
            return;
        }
        uint8_t next = (command_head + 1U) % COMMAND_QUEUE_SIZE;
        if (UART_rx_data >= 'A' && UART_rx_data <= 'I')
        {
            if (next != command_tail)
            {
                command_queue[command_head] = UART_rx_data;
                __DMB();
                command_head = next;
            }
            else
                uart_command_drops++;
        }
        receive_arm();
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6)
    {
        /* HAL can terminate RX, TX DMA, or both. Abort/rearm in main, and never
     * treat the last RX byte as a new command on an error callback. */
        uart_transport_errors++;
        uart_error_pending = 1;
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART6)
    {
        ready_flag.Tx_ready = 1;
    }
}
