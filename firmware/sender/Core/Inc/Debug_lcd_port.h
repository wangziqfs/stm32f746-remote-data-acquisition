#ifndef __DEBUG_LCD_PORT_H
#define __DEBUG_LCD_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define DEBUG_LCD_WIDTH          480
#define DEBUG_LCD_HEIGHT         272

#define DEBUG_LCD_COLOR_BLACK    0x0000
#define DEBUG_LCD_COLOR_GRID     0x3186
#define DEBUG_LCD_COLOR_WHITE    0xFFFF
#define DEBUG_LCD_COLOR_YELLOW   0xFFE0
#define DEBUG_LCD_COLOR_CYAN     0x07FF
#define DEBUG_LCD_COLOR_GREEN    0x07E0
#define DEBUG_LCD_COLOR_MAGENTA  0xF81F
#define DEBUG_LCD_COLOR_ORANGE   0xFD20

void Debug_LCD_Port_Init(void);
void Debug_LCD_Port_FillRect(uint16_t x, uint16_t y, uint16_t width,
                             uint16_t height, uint16_t color);
void Debug_LCD_Port_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1,
                             uint16_t y1, uint16_t color);
void Debug_LCD_Port_DrawText(uint16_t x, uint16_t y, const char *text,
                             uint16_t color);
void Debug_LCD_Port_Present(void);

#ifdef __cplusplus
}
#endif

#endif /* __DEBUG_LCD_PORT_H */
