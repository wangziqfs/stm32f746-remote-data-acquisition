#ifndef __FUNCTION_H
#define __FUNCTION_H

#include "stm32f7xx_hal.h"

#define ADC_CHANNEL_COUNT         2   //两通道
#define ADC_CHANNEL_BUFFER_SIZE   50  //通道前后点数


#define CHANNEL_BUFFER_SIZE       (ADC_CHANNEL_BUFFER_SIZE * 2)

#define ADC_BUFFER_SIZE           (CHANNEL_BUFFER_SIZE * ADC_CHANNEL_COUNT)//adc缓冲区总点数


#define SCAN_TIME_10MS            10000
#define SCAN_TIME_5MS             5000
#define SCAN_TIME_1MS             1000

#define PWM_DEFAULT_FREQUENCY     1000

typedef struct
{
  uint8_t CH1_ready_0;
  uint8_t CH1_ready_1;
  uint8_t CH2_ready_0;
  uint8_t CH2_ready_1;
  uint8_t digital_ready_0;
  uint8_t digital_ready_1;
  uint8_t Tx_ready;//发送结束的标志
  uint8_t uart_send_ready;//40ms的发送标志
} Ready_flag;

extern volatile Ready_flag ready_flag;

extern volatile uint16_t ADC_buffer[ADC_BUFFER_SIZE];

extern uint16_t CH1_data[ADC_CHANNEL_BUFFER_SIZE];
extern uint16_t CH2_data[ADC_CHANNEL_BUFFER_SIZE];

extern uint8_t digital_data[ADC_CHANNEL_BUFFER_SIZE];

extern uint16_t CH1_average;
extern uint32_t CH1_voltage;

extern uint16_t CH2_average;
extern uint32_t CH2_voltage;

extern uint8_t CH3_buffer[CHANNEL_BUFFER_SIZE];
extern uint8_t CH4_buffer[CHANNEL_BUFFER_SIZE];
extern uint8_t CH5_buffer[CHANNEL_BUFFER_SIZE];

extern volatile uint16_t digital_index;

/* Main-context API. A frame is available only after a coherent complete block. */
void Acquisition_start(void);
void Acquisition_process(void);
uint8_t Acquisition_frame_ready(void);
uint8_t Acquisition_scan_code(void);
/* Main only, after the peripheral's DMA requests/triggers have been stopped. */
HAL_StatusTypeDef Sender_dma_prepare(DMA_HandleTypeDef *dma);
extern volatile uint32_t acquisition_dropped_blocks;
extern volatile uint32_t acquisition_generation;
extern volatile uint32_t acquisition_irq_max_cycles;
extern volatile uint32_t acquisition_copy_max_cycles;
extern volatile uint32_t acquisition_digital_max_cycles;

void CH1_process();
void CH1_dataprocess(uint32_t start_index);

void CH2_process();
void CH2_dataprocess(uint32_t start_index);

void set_scan_time(uint32_t scan_time);

void PWM_process(uint32_t frequency);
void PWM_set_frequency(uint32_t frequency);
void PWM_stop();


void digital_process();
void digital_data_process();
void digital_dataprocess(uint32_t start_index);

#ifdef __cplusplus
}
#endif

#endif /* __FUNCTION_H */
