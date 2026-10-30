/* 中文：CN13 USB FS设备模式，向PC暴露只读RAM盘；停止/更新/重连由GUI任务调度。 */
#ifndef DISPLAY_USB_H
#define DISPLAY_USB_H
#include "scope_storage.h"
int Display_UsbStart(ScopeStorage *storage);
/* 中文：SD已经卸载FatFs时，向电脑提供整卡只读访问及全部历史快照。 */
int Display_UsbStartCard(void);
void Display_UsbStop(void);
extern volatile uint32_t display_usb_reads,display_usb_errors;
extern volatile uint8_t display_usb_started;
#endif
