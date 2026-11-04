/* FT5336触摸独立适配；上电配置暂未就绪时在任务中重试，不阻塞协议处理。 */
#include "display_board.h"
#include "main.h"
#include "GUI.h"
#include <string.h>
extern I2C_HandleTypeDef hi2c3;
volatile uint32_t display_touch_errors, display_touch_samples, display_touch_init_failures;
volatile uint16_t display_touch_x, display_touch_y;
volatile uint8_t display_touch_pressed, display_touch_ready;
static uint32_t last_touch;

void Display_TouchInit(void)
{
    last_touch = HAL_GetTick();
    display_touch_ready = 0;
}

/* 20ms尝试一次；配置NACK单独计数，避免把可恢复的上电就绪过程当作持续读错。 */
void Display_TouchPoll(void)
{
    uint8_t b[5], mode = 0;
    uint16_t x, y;
    uint32_t now = HAL_GetTick();
    GUI_PID_STATE state;
    if ((uint32_t)(now - last_touch) < 20)
        return;
    last_touch = now;
    if (!display_touch_ready)
    {
        if (HAL_I2C_Mem_Write(&hi2c3, 0x70, 0xA4, I2C_MEMADD_SIZE_8BIT, &mode, 1, 10) != HAL_OK)
            display_touch_init_failures++;
        else
            display_touch_ready = 1;
        return;
    }
    /* I2C错误不向GUI伪造松开，防止按住控件时错误地生成多次点击。 */
    if (HAL_I2C_Mem_Read(&hi2c3, 0x70, 0x02, I2C_MEMADD_SIZE_8BIT, b, 5, 10) != HAL_OK)
    {
        display_touch_errors++;
        return;
    }
    memset(&state, 0, sizeof(state));
    state.x = display_touch_x;
    state.y = display_touch_y;
    if ((b[0] & 15u) > 0 && (b[0] & 15u) <= 5 && (b[1] >> 6) != 1)
    {
        y = (uint16_t)(((b[1] & 15u) << 8) | b[2]);
        x = (uint16_t)(((b[3] & 15u) << 8) | b[4]);
        if (x < 480 && y < 272)
        {
            state.x = x;
            state.y = y;
            state.Pressed = 1;
            display_touch_x = x;
            display_touch_y = y;
        }
    }
    display_touch_samples++;
    display_touch_pressed = (uint8_t)state.Pressed;
    GUI_TOUCH_StoreStateEx(&state);
}
