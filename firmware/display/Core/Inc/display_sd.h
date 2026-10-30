/* 中文：板载CN3 MicroSD端口；FatFs写入与USB只读严格互斥，不提供格式化。 */
#ifndef DISPLAY_SD_H
#define DISPLAY_SD_H
#include "scope_archive.h"
extern ScopeArchive display_archive;
/* 中文：0未初始化，1无卡，2硬件失败，3文件系统失败，4就绪，5保存中，6保存失败。 */
extern volatile uint32_t display_sd_status,display_sd_blocks,display_sd_error;
extern volatile uint8_t display_sd_usb_owned;
extern uint8_t display_sd_boot[512];
int Display_SDInit(void);
int Display_SDAvailable(void);
int Display_SDBegin(const ScopeStorage *snapshot);
void Display_SDPoll(void);
void Display_SDUsbOwn(int enabled);
int Display_SDUsbRead(uint8_t *buffer,uint32_t sector,uint16_t count);
#endif
