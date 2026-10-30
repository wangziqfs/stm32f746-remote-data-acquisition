/* 中文：显示板缓存、SDRAM检查、触摸输入与故障入口，与GUIBuilder控件ID无关。 */
#ifndef DISPLAY_BOARD_H
#define DISPLAY_BOARD_H
#include <stdint.h>
extern volatile uint32_t display_fault,display_touch_errors,display_touch_samples;
extern volatile uint16_t display_touch_x,display_touch_y;
extern volatile uint8_t display_touch_pressed,display_touch_ready;
/* 中文：区分上电配置暂未就绪与已就绪后的读取错误，保留真实诊断。 */
extern volatile uint32_t display_touch_init_failures;
void Display_BoardPrepare(void);
int Display_SdramCheck(void);
void Display_TouchInit(void);
void Display_TouchPoll(void);
void Display_Fatal(uint32_t code);
#endif
