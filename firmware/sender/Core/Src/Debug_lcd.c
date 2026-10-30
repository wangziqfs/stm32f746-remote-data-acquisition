#include "Debug_lcd.h"
#include "Debug_lcd_port.h"
#include "stm32f7xx_hal.h"

#define DEBUG_LCD_REFRESH_INTERVAL  50
#define DEBUG_LCD_PLOT_LEFT         36
#define DEBUG_LCD_PLOT_RIGHT        476
#define DEBUG_LCD_ANALOG_HEIGHT     63
#define DEBUG_LCD_DIGITAL_HEIGHT    40

#if DEBUG_LCD_ENABLE

uint32_t Debug_LCD_last_refresh;
uint16_t Debug_LCD_ch1_snapshot[DEBUG_LCD_POINT_COUNT];
uint16_t Debug_LCD_ch2_snapshot[DEBUG_LCD_POINT_COUNT];
uint8_t Debug_LCD_digital_snapshot[DEBUG_LCD_POINT_COUNT];

void Debug_LCD_DrawGrid(uint16_t top, uint16_t height, const char *label,
                        uint16_t color)
{
  uint16_t middle = top + (height / 2);

  Debug_LCD_Port_DrawText(2, top + (height / 2) - 3, label, color);
  Debug_LCD_Port_DrawLine(DEBUG_LCD_PLOT_LEFT, top, DEBUG_LCD_PLOT_RIGHT,
                          top, DEBUG_LCD_COLOR_GRID);
  Debug_LCD_Port_DrawLine(DEBUG_LCD_PLOT_LEFT, middle, DEBUG_LCD_PLOT_RIGHT,
                          middle, DEBUG_LCD_COLOR_GRID);
  Debug_LCD_Port_DrawLine(DEBUG_LCD_PLOT_LEFT, top + height - 1,
                          DEBUG_LCD_PLOT_RIGHT, top + height - 1,
                          DEBUG_LCD_COLOR_GRID);
}

void Debug_LCD_DrawAnalog(const uint16_t *data, uint16_t top,
                          uint16_t height, uint16_t color)
{
  uint16_t i;
  uint16_t x0;
  uint16_t x1;
  uint16_t y0;
  uint16_t y1;

  for (i = 1; i < DEBUG_LCD_POINT_COUNT; i++)
  {
    x0 = DEBUG_LCD_PLOT_LEFT + ((i - 1) *
         (DEBUG_LCD_PLOT_RIGHT - DEBUG_LCD_PLOT_LEFT)) /
         (DEBUG_LCD_POINT_COUNT - 1);
    x1 = DEBUG_LCD_PLOT_LEFT + (i *
         (DEBUG_LCD_PLOT_RIGHT - DEBUG_LCD_PLOT_LEFT)) /
         (DEBUG_LCD_POINT_COUNT - 1);
    y0 = top + 2 + ((3300 - data[i - 1]) * (height - 5)) / 3300;
    y1 = top + 2 + ((3300 - data[i]) * (height - 5)) / 3300;
    Debug_LCD_Port_DrawLine(x0, y0, x1, y1, color);
  }
}

void Debug_LCD_DrawDigital(uint8_t channel_bit, uint16_t top,
                           uint16_t height, uint16_t color)
{
  uint16_t i;
  uint16_t x0;
  uint16_t x1;
  uint16_t y0;
  uint16_t y1;

  for (i = 1; i < DEBUG_LCD_POINT_COUNT; i++)
  {
    x0 = DEBUG_LCD_PLOT_LEFT + ((i - 1) *
         (DEBUG_LCD_PLOT_RIGHT - DEBUG_LCD_PLOT_LEFT)) /
         (DEBUG_LCD_POINT_COUNT - 1);
    x1 = DEBUG_LCD_PLOT_LEFT + (i *
         (DEBUG_LCD_PLOT_RIGHT - DEBUG_LCD_PLOT_LEFT)) /
         (DEBUG_LCD_POINT_COUNT - 1);
    y0 = (Debug_LCD_digital_snapshot[i - 1] & channel_bit) != 0 ?
         top + 5 : top + height - 6;
    y1 = (Debug_LCD_digital_snapshot[i] & channel_bit) != 0 ?
         top + 5 : top + height - 6;
    Debug_LCD_Port_DrawLine(x0, y0, x1, y0, color);
    Debug_LCD_Port_DrawLine(x1, y0, x1, y1, color);
  }
}

void Debug_LCD_DrawFrame(void)
{
  Debug_LCD_Port_FillRect(0, 0, DEBUG_LCD_WIDTH, DEBUG_LCD_HEIGHT,
                          DEBUG_LCD_COLOR_BLACK);
  Debug_LCD_DrawGrid(4, DEBUG_LCD_ANALOG_HEIGHT, "CH1",
                     DEBUG_LCD_COLOR_YELLOW);
  Debug_LCD_DrawGrid(70, DEBUG_LCD_ANALOG_HEIGHT, "CH2",
                     DEBUG_LCD_COLOR_CYAN);
  Debug_LCD_DrawGrid(136, DEBUG_LCD_DIGITAL_HEIGHT, "CH3",
                     DEBUG_LCD_COLOR_GREEN);
  Debug_LCD_DrawGrid(180, DEBUG_LCD_DIGITAL_HEIGHT, "CH4",
                     DEBUG_LCD_COLOR_MAGENTA);
  Debug_LCD_DrawGrid(224, DEBUG_LCD_DIGITAL_HEIGHT, "CH5",
                     DEBUG_LCD_COLOR_ORANGE);
}

#endif /* DEBUG_LCD_ENABLE */

void Debug_LCD_Init(void)
{
#if DEBUG_LCD_ENABLE
  Debug_LCD_Port_Init();
  Debug_LCD_DrawFrame();
  Debug_LCD_Port_Present();
  Debug_LCD_last_refresh = HAL_GetTick();
#endif
}

void Debug_LCD_Process(const volatile uint16_t *ch1,
                       const volatile uint16_t *ch2,
                       const volatile uint8_t *digital)
{
#if DEBUG_LCD_ENABLE
  uint16_t i;
  uint32_t current_tick = HAL_GetTick();

  if ((current_tick - Debug_LCD_last_refresh) < DEBUG_LCD_REFRESH_INTERVAL)
  {
    return;
  }
  Debug_LCD_last_refresh = current_tick;

  for (i = 0; i < DEBUG_LCD_POINT_COUNT; i++)
  {
    Debug_LCD_ch1_snapshot[i] = ch1[i];
    Debug_LCD_ch2_snapshot[i] = ch2[i];
    Debug_LCD_digital_snapshot[i] = digital[i];
  }

  Debug_LCD_DrawFrame();
  Debug_LCD_DrawAnalog(Debug_LCD_ch1_snapshot, 4, DEBUG_LCD_ANALOG_HEIGHT,
                       DEBUG_LCD_COLOR_YELLOW);
  Debug_LCD_DrawAnalog(Debug_LCD_ch2_snapshot, 70, DEBUG_LCD_ANALOG_HEIGHT,
                       DEBUG_LCD_COLOR_CYAN);
  Debug_LCD_DrawDigital(0x01, 136, DEBUG_LCD_DIGITAL_HEIGHT,
                        DEBUG_LCD_COLOR_GREEN);
  Debug_LCD_DrawDigital(0x02, 180, DEBUG_LCD_DIGITAL_HEIGHT,
                        DEBUG_LCD_COLOR_MAGENTA);
  Debug_LCD_DrawDigital(0x04, 224, DEBUG_LCD_DIGITAL_HEIGHT,
                        DEBUG_LCD_COLOR_ORANGE);
  Debug_LCD_Port_Present();
#else
  (void)ch1;
  (void)ch2;
  (void)digital;
#endif
}
