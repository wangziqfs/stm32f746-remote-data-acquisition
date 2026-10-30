/* 中文：供用户自建GUI页面调用的数据与控制接口；只允许在GUI/默认任务中调用。 */
#ifndef DISPLAY_BACKEND_H
#define DISPLAY_BACKEND_H
#include "scope_core.h"
extern volatile uint32_t display_stage,display_send_failures;
int Display_BackendInit(void);
void Display_BackendPoll(void);
const ScopeModel *Display_GetModel(void);
/* 中文：1～5切换CH1/CH2/D1/D2/D3；7发送一次PWM NEXT；6兼容循环时基。 */
int Display_Action(int action);
int Display_SelectTime(uint16_t microseconds);
/* 中文：由独立display_view.c覆盖此弱钩子驱动用户两图；参数仅在同一任务中读取。 */
void Display_OnModel(const ScopeModel *model,uint32_t now);
#endif
