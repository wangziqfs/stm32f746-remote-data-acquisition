#ifndef __DEBUG_LCD_H
#define __DEBUG_LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "Debug_lcd_config.h"

#define DEBUG_LCD_POINT_COUNT  50

void Debug_LCD_Init(void);
void Debug_LCD_Process(const volatile uint16_t *ch1,
                       const volatile uint16_t *ch2,
                       const volatile uint8_t *digital);

#ifdef __cplusplus
}
#endif

#endif /* __DEBUG_LCD_H */
