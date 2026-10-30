#include "Debug_lcd_port.h"
#include "Debug_lcd_config.h"

#if DEBUG_LCD_ENABLE

#include "../../Drivers/BSP/STM32746G-Discovery/stm32746g_discovery_lcd.h"

#define DEBUG_LCD_FRAME_BUFFER_0  0xC0000000
#define DEBUG_LCD_FRAME_BUFFER_1  0xC0040000

uint16_t *Debug_LCD_frame_buffer = (uint16_t *)DEBUG_LCD_FRAME_BUFFER_0;

void Debug_LCD_Port_MPU_Config(void)
{
  MPU_Region_InitTypeDef region = {0};

  HAL_MPU_Disable();

  /* 主程序的默认保护区禁止外部存储访问，LCD 单独放行帧缓冲区。 */
  region.Enable = MPU_REGION_ENABLE;
  region.Number = MPU_REGION_NUMBER1;
  region.BaseAddress = 0xC0000000;
  region.Size = MPU_REGION_SIZE_8MB;
  region.SubRegionDisable = 0;
  region.TypeExtField = MPU_TEX_LEVEL1;
  region.AccessPermission = MPU_REGION_FULL_ACCESS;
  region.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  region.IsShareable = MPU_ACCESS_SHAREABLE;
  region.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  region.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  HAL_MPU_ConfigRegion(&region);

  /* FMC 控制寄存器使用设备内存属性，允许 BSP 初始化 SDRAM。 */
  region.Number = MPU_REGION_NUMBER2;
  region.BaseAddress = 0xA0000000;
  region.Size = MPU_REGION_SIZE_8KB;
  region.TypeExtField = MPU_TEX_LEVEL0;
  region.IsBufferable = MPU_ACCESS_BUFFERABLE;
  HAL_MPU_ConfigRegion(&region);

  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

void BSP_SDRAM_MspInit(SDRAM_HandleTypeDef *hsdram, void *Params)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  (void)hsdram;
  (void)Params;

  __HAL_RCC_FMC_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();

  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FAST;
  GPIO_InitStruct.Alternate = GPIO_AF12_FMC;

  GPIO_InitStruct.Pin = GPIO_PIN_3;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_8 |
                        GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 |
                        GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 |
                        GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                        GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                        GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 |
                        GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 |
                        GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 |
                        GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 |
                        GPIO_PIN_5 | GPIO_PIN_8 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_3 | GPIO_PIN_5;
  HAL_GPIO_Init(GPIOH, &GPIO_InitStruct);
}

void Debug_LCD_Port_Init(void)
{
  Debug_LCD_Port_MPU_Config();
  BSP_LCD_Init();
  BSP_LCD_LayerRgb565Init(0, DEBUG_LCD_FRAME_BUFFER_0);
  BSP_LCD_SelectLayer(0);
  BSP_LCD_DisplayOn();
  Debug_LCD_Port_FillRect(0, 0, DEBUG_LCD_WIDTH, DEBUG_LCD_HEIGHT,
                          DEBUG_LCD_COLOR_BLACK);
  Debug_LCD_frame_buffer = (uint16_t *)DEBUG_LCD_FRAME_BUFFER_1;
  Debug_LCD_Port_FillRect(0, 0, DEBUG_LCD_WIDTH, DEBUG_LCD_HEIGHT,
                          DEBUG_LCD_COLOR_BLACK);
}

void Debug_LCD_Port_FillRect(uint16_t x, uint16_t y, uint16_t width,
                             uint16_t height, uint16_t color)
{
  uint16_t row;
  uint16_t column;

  for (row = y; row < y + height; row++)
  {
    for (column = x; column < x + width; column++)
    {
      Debug_LCD_frame_buffer[(row * DEBUG_LCD_WIDTH) + column] = color;
    }
  }
}

void Debug_LCD_Port_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1,
                             uint16_t y1, uint16_t color)
{
  int32_t x = x0;
  int32_t y = y0;
  int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
  int32_t sx = x0 < x1 ? 1 : -1;
  int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0;
  int32_t sy = y0 < y1 ? 1 : -1;
  int32_t error = dx + dy;
  int32_t twice_error;

  while (1)
  {
    Debug_LCD_frame_buffer[(y * DEBUG_LCD_WIDTH) + x] = color;

    if ((x == x1) && (y == y1))
    {
      break;
    }

    twice_error = error * 2;
    if (twice_error >= dy)
    {
      error += dy;
      x += sx;
    }
    if (twice_error <= dx)
    {
      error += dx;
      y += sy;
    }
  }
}

uint8_t Debug_LCD_FontRow(char character, uint8_t row)
{
  const uint8_t glyph_c[7] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E};
  const uint8_t glyph_h[7] = {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11};
  const uint8_t glyph_0[7] = {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E};
  const uint8_t glyph_1[7] = {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E};
  const uint8_t glyph_2[7] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F};
  const uint8_t glyph_3[7] = {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E};
  const uint8_t glyph_4[7] = {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02};
  const uint8_t glyph_5[7] = {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E};

  if (character == 'C') return glyph_c[row];
  if (character == 'H') return glyph_h[row];
  if (character == '0') return glyph_0[row];
  if (character == '1') return glyph_1[row];
  if (character == '2') return glyph_2[row];
  if (character == '3') return glyph_3[row];
  if (character == '4') return glyph_4[row];
  if (character == '5') return glyph_5[row];
  return 0;
}

void Debug_LCD_Port_DrawText(uint16_t x, uint16_t y, const char *text,
                             uint16_t color)
{
  uint8_t row;
  uint8_t column;
  uint8_t pixels;

  while (*text != 0)
  {
    for (row = 0; row < 7; row++)
    {
      pixels = Debug_LCD_FontRow(*text, row);
      for (column = 0; column < 5; column++)
      {
        if ((pixels & (1 << (4 - column))) != 0)
        {
          Debug_LCD_frame_buffer[((y + row) * DEBUG_LCD_WIDTH) + x + column] = color;
        }
      }
    }
    x += 6;
    text++;
  }
}

void Debug_LCD_Port_Present(void)
{
  BSP_LCD_SetLayerAddress_NoReload(0, (uint32_t)Debug_LCD_frame_buffer);
  BSP_LCD_Reload(LCD_RELOAD_VERTICAL_BLANKING);

  if (Debug_LCD_frame_buffer == (uint16_t *)DEBUG_LCD_FRAME_BUFFER_0)
  {
    Debug_LCD_frame_buffer = (uint16_t *)DEBUG_LCD_FRAME_BUFFER_1;
  }
  else
  {
    Debug_LCD_frame_buffer = (uint16_t *)DEBUG_LCD_FRAME_BUFFER_0;
  }
}

#endif /* DEBUG_LCD_ENABLE */
