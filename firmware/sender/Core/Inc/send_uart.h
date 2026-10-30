#ifndef __SEND_UART_H
#define __SEND_UART_H

#include "stm32f7xx_hal.h"

#define UART_CHANNEL_COUNT          5
#define UART_TX_BUFFER_SIZE         258
#define UART_FRAME_HEADER_0         0xAA
#define UART_FRAME_HEADER_1         0x55
#define UART_FRAME_TYPE_DATA        0x01

#define UART_SCAN_TIME_10MS         0
#define UART_SCAN_TIME_5MS          1
#define UART_SCAN_TIME_1MS          2

typedef struct
{
  uint32_t CH1_count;
  uint32_t CH2_count;
  uint32_t CH3_count;
  uint32_t CH4_count;
  uint32_t CH5_count;
  uint32_t pwm_count;  /* PWM 频率挡位：0～5 */
} Command_count;

extern Command_count command_count;
extern uint32_t pwm_frequency[6];
extern uint8_t channel_enable[UART_CHANNEL_COUNT];
extern uint8_t UART_scan_time_code;
extern uint8_t UART_rx_data;
extern uint8_t UART_tx_buffer[UART_TX_BUFFER_SIZE];
extern uint16_t UART_tx_length;
extern volatile uint32_t uart_command_drops;
extern volatile uint32_t uart_transport_errors;

void uart_data_16to8(uint16_t *index, uint16_t data);
void Send_uart_start(void);
void Send_uart_process(void);
/* Main-context command execution; ISR callers must use the RX queue. */
void Tx_command_process(uint8_t command);
void Send_uart_frame_build(void);

#endif /* __SEND_UART_H */
