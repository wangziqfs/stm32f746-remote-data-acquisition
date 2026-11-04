/* 保存调度器独立于emWin；冻结帧、等待换屏、断开USB、分步写盘、重新枚举。 */
#ifndef DISPLAY_EXPORT_H
#define DISPLAY_EXPORT_H
#include "scope_storage.h"
extern ScopeStorage display_storage;
extern ScopeFrame display_saved_frame;
extern volatile uint32_t display_save_count, display_save_errors;
/* 0空闲，1等待真实换屏，2USB断开等待，3分步生成文件，4SD写入/读回核验。 */
extern volatile uint8_t display_save_state;
void Display_ExportInit(uint8_t *disk, uint16_t *screenshot);
int Display_ExportRequest(const ScopeFrame *frame, uint32_t now, uint32_t presented);
void Display_ExportPoll(const uint16_t *front, uint32_t presented, int settled, uint32_t now);
#endif
