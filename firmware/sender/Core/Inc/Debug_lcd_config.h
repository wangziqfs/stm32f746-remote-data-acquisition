#ifndef __DEBUG_LCD_CONFIG_H
#define __DEBUG_LCD_CONFIG_H

/*
 * LCD 仅用于本地调试。
 * 1：编译并启用 LCD 波形显示。
 * 0：关闭全部 LCD、BSP 和显示外设代码，不影响采集、PWM 与串口功能。
 */
#define DEBUG_LCD_ENABLE  1

#endif /* __DEBUG_LCD_CONFIG_H */
