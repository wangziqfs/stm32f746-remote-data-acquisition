/* 上电首次NACK需重试；读错不伪造松手，恢复后坐标与释放正确。 */
#include "main.h"
#include "GUI.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "../Core/Src/display_touch.c"
I2C_HandleTypeDef hi2c3;
static uint32_t now;
static unsigned writes, stored;
static int read_bad, pressed = 1;
static GUI_PID_STATE last;

uint32_t HAL_GetTick(void)
{
    return now;
}

int HAL_I2C_Mem_Write(I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t sz, uint8_t *d,
                      uint16_t n, uint32_t t)
{
    (void)h;
    (void)sz;
    (void)n;
    (void)t;
    assert(a == 0x70 && r == 0xa4 && *d == 0);
    writes++;
    return writes == 1 ? 1 : 0;
}

int HAL_I2C_Mem_Read(I2C_HandleTypeDef *h, uint16_t a, uint16_t r, uint16_t sz, uint8_t *d,
                     uint16_t n, uint32_t t)
{
    (void)h;
    (void)a;
    (void)r;
    (void)sz;
    (void)n;
    (void)t;
    if (read_bad)
        return 1;
    memset(d, 0, 5);
    d[0] = (uint8_t)pressed;
    d[2] = 100;
    d[3] = 1;
    d[4] = 44;
    return 0;
}

void GUI_TOUCH_StoreStateEx(const GUI_PID_STATE *s)
{
    last = *s;
    stored++;
}

int main(void)
{
    Display_TouchInit();
    now = 20;
    Display_TouchPoll();
    assert(writes == 1 && !display_touch_ready && stored == 0);
    now = 40;
    Display_TouchPoll();
    assert(writes == 2 && display_touch_ready && display_touch_init_failures == 1);
    now = 60;
    Display_TouchPoll();
    assert(stored == 1 && last.Pressed && last.x == 300 && last.y == 100);
    read_bad = 1;
    now = 80;
    Display_TouchPoll();
    assert(stored == 1 && display_touch_pressed && display_touch_errors == 1);
    read_bad = 0;
    pressed = 0;
    now = 100;
    Display_TouchPoll();
    assert(stored == 2 && !last.Pressed);
    puts("PASS touch: startup NACK retry, coordinates, error-hold and release");
    return 0;
}
