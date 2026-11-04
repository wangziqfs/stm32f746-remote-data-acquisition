/* 主机测试的最小HAL替身，仅供测试，不参与板上固件。 */
#ifndef TEST_MAIN_H
#define TEST_MAIN_H
#include <stdint.h>
#include <stddef.h>

typedef struct
{
    uint32_t NDTR;
} DMA_Stream_TypeDef;

typedef struct
{
    DMA_Stream_TypeDef *Instance;
} DMA_HandleTypeDef;

typedef struct
{
    DMA_HandleTypeDef *hdmarx;
    unsigned idle, enabled;
} UART_HandleTypeDef;

#define HAL_OK 0
#define UART_FLAG_IDLE 1
#define UART_IT_IDLE 1
#define UART_RXDATA_FLUSH_REQUEST 1
/* 模拟启动前残留的真实UART错误标志，Receive_DMA不得带旧错启动。 */
extern unsigned scope_stale_errors;
#define UART_CLEAR_PEF 1u
#define UART_CLEAR_FEF 2u
#define UART_CLEAR_NEF 4u
#define UART_CLEAR_OREF 8u
#define __HAL_UART_CLEAR_FLAG(h, f) ((void)(h), scope_stale_errors &= ~(f))
extern unsigned scope_flushes;
#define __HAL_UART_SEND_REQ(h, r) ((void)(h), (void)(r), scope_flushes++)
#define I2C_MEMADD_SIZE_8BIT 1
#define __HAL_DMA_GET_COUNTER(h) ((h)->Instance->NDTR)
#define __HAL_UART_GET_FLAG(h, f) ((void)(f), (h)->idle)
#define __HAL_UART_GET_IT_SOURCE(h, f) ((void)(f), (h)->enabled)
#define __HAL_UART_CLEAR_IDLEFLAG(h) ((h)->idle = 0)
#define __HAL_UART_ENABLE_IT(h, f) ((void)(f), (h)->enabled = 1)
#define __HAL_UART_DISABLE_IT(h, f) ((void)(f), (h)->enabled = 0)
#define __DMB() ((void)0)

static inline uint32_t __get_PRIMASK(void)
{
    return 0;
}

static inline void __disable_irq(void)
{
}

static inline void __set_PRIMASK(uint32_t m)
{
    (void)m;
}

typedef struct
{
    int unused;
} I2C_HandleTypeDef;

uint32_t HAL_GetTick(void);
int HAL_I2C_Mem_Write(I2C_HandleTypeDef *, uint16_t, uint16_t, uint16_t, uint8_t *, uint16_t,
                      uint32_t);
int HAL_I2C_Mem_Read(I2C_HandleTypeDef *, uint16_t, uint16_t, uint16_t, uint8_t *, uint16_t,
                     uint32_t);
int HAL_UART_Receive_DMA(UART_HandleTypeDef *, uint8_t *, uint16_t);
int HAL_UART_AbortReceive(UART_HandleTypeDef *);
int HAL_UART_Transmit(UART_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
#endif
