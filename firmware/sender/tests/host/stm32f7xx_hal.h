#ifndef TEST_HAL_H
#define TEST_HAL_H
#include <stdint.h>

typedef struct
{
    uint32_t CTRL, CYCCNT, LAR;
} TestDWT;

typedef struct
{
    uint32_t DEMCR;
} TestCoreDebug;

extern TestDWT test_dwt;
extern TestCoreDebug test_core_debug;
extern uint32_t SystemCoreClock;
#define DWT (&test_dwt)
#define CoreDebug (&test_core_debug)
#define DWT_CTRL_CYCCNTENA_Msk 1U
#define CoreDebug_DEMCR_TRCENA_Msk (1U << 24)
#define __HAL_DBGMCU_FREEZE_TIM2() ((void)0)

typedef enum
{
    HAL_OK,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT
} HAL_StatusTypeDef;

typedef enum
{
    HAL_DMA_STATE_RESET,
    HAL_DMA_STATE_READY,
    HAL_DMA_STATE_BUSY,
    HAL_DMA_STATE_TIMEOUT
} HAL_DMA_StateTypeDef;

typedef struct
{
    uint32_t ndtr;
    HAL_DMA_StateTypeDef State;
} DMA_HandleTypeDef;

typedef struct
{
    void *Instance;
    DMA_HandleTypeDef *DMA_Handle;
} ADC_HandleTypeDef;

typedef struct
{
    void *Instance;
    uint32_t arr, cnt, ccr;
} TIM_HandleTypeDef;

typedef struct
{
    void *Instance;
    uint32_t ErrorCode;
    DMA_HandleTypeDef *hdmatx;
} UART_HandleTypeDef;

#define TIM1 ((void *)1)
#define TIM2 ((void *)2)
#define TIM3 ((void *)3)
#define ADC3 ((void *)4)
#define USART6 ((void *)6)
#define GPIOI ((void *)7)
#define GPIOG ((void *)8)
#define GPIO_PIN_3 8
#define GPIO_PIN_2 4
#define GPIO_PIN_7 128
#define GPIO_PIN_SET 1
#define TIM_CHANNEL_1 1
#define TIM_EVENTSOURCE_UPDATE 1
#define TIM_FLAG_UPDATE 1
#define HAL_UART_ERROR_DMA 16
#define HAL_UART_ERROR_NONE 0
#define __HAL_TIM_SET_AUTORELOAD(h, v) ((h)->arr = (v))
#define __HAL_TIM_SET_COUNTER(h, v) ((h)->cnt = (v))
#define __HAL_TIM_SET_COMPARE(h, c, v) ((h)->ccr = (v))
#define __HAL_TIM_CLEAR_FLAG(h, f) ((void)(h))
#define __HAL_DMA_GET_COUNTER(h) test_dma_counter(h)
uint32_t test_dma_counter(DMA_HandleTypeDef *h);
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t value);
void __DMB(void);
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *h);
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *h);
HAL_StatusTypeDef HAL_TIM_GenerateEvent(TIM_HandleTypeDef *h, uint32_t e);
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *h, uint32_t c);
HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *h, uint32_t c);
HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef *h);
HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef *h, uint32_t *p, uint32_t n);
HAL_DMA_StateTypeDef HAL_DMA_GetState(DMA_HandleTypeDef *h);
HAL_StatusTypeDef HAL_DMA_Abort(DMA_HandleTypeDef *h);
HAL_StatusTypeDef HAL_DMA_Init(DMA_HandleTypeDef *h);
int HAL_GPIO_ReadPin(void *p, uint16_t pin);
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h, uint8_t *p, uint16_t n);
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *h, uint8_t *p, uint16_t n);
HAL_StatusTypeDef HAL_UART_Abort(UART_HandleTypeDef *h);
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *h);
HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *h);
uint32_t HAL_GetTick(void);
#endif
