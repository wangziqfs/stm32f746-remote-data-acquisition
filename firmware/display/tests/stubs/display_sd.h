/* 主机控件/USB测试只替换SD硬件边界；FatFs持久化另用真实库测试。 */
#ifndef TEST_DISPLAY_SD_H
#define TEST_DISPLAY_SD_H
#include "scope_storage.h"

typedef struct
{
    uint32_t last_id;
} ScopeArchive;

extern ScopeArchive display_archive;
extern volatile uint32_t display_sd_status, display_sd_blocks, display_sd_error;
int Display_SDInit(void);
int Display_SDAvailable(void);
int Display_SDBegin(const ScopeStorage *);
void Display_SDPoll(void);
void Display_SDUsbOwn(int enabled);
int Display_SDUsbRead(uint8_t *, uint32_t, uint16_t);
#endif
