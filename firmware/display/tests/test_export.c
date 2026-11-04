/* 验证保存控制器等到真实换屏、USB停止后才写盘，且拒绝重复保存。 */
#include "display_export.h"
#include "display_usb.h"
#include "display_sd.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t disk[SCOPE_DISK_BYTES];
static uint16_t copy[480 * 272], front[480 * 272];
static unsigned connected, starts, stops;
/* 覆盖原RAM备用路径和新的SD完成确认路径。 */
ScopeArchive display_archive;
volatile uint32_t display_sd_status, display_sd_blocks, display_sd_error;
static int sd_enabled;
static uint32_t sd_pending;

int Display_SDInit(void)
{
    display_sd_status = sd_enabled ? 4 : 1;
    return sd_enabled;
}

int Display_SDAvailable(void)
{
    return sd_enabled && display_sd_status == 4;
}

int Display_SDBegin(const ScopeStorage *s)
{
    sd_pending = s->capture_id;
    display_sd_status = 5;
    return 1;
}

void Display_SDPoll(void)
{
    display_archive.last_id = sd_pending;
    display_sd_status = 4;
}

int Display_UsbStartCard(void)
{
    assert(Display_SDAvailable());
    connected = 1;
    starts++;
    return 1;
}

int Display_UsbStart(ScopeStorage *s)
{
    assert(s->valid && !s->busy);
    connected = 1;
    starts++;
    return 1;
}

void Display_UsbStop(void)
{
    connected = 0;
    stops++;
}

int main(void)
{
    ScopeFrame f;
    unsigned i;
    memset(&f, 0, sizeof(f));
    f.period_us = 20;
    f.config.timebase_us = 1000;
    f.config.mask = 31;
    Display_ExportInit(disk, copy);
    assert(connected && starts == 1);
    assert(Display_ExportRequest(&f, 100, 10));
    assert(!Display_ExportRequest(&f, 100, 10));
    Display_ExportPoll(front, 10, 1, 101);
    assert(connected && display_save_state == 1);
    Display_ExportPoll(front, 11, 0, 102);
    assert(connected);
    front[0] = 0xf800;
    Display_ExportPoll(front, 11, 1, 103);
    assert(!connected && copy[0] == 0xf800 && stops == 1);
    Display_ExportPoll(front, 11, 1, 352);
    assert(display_save_state == 2);
    Display_ExportPoll(front, 11, 1, 353);
    assert(display_save_state == 3 && !connected);
    for (i = 0; i < 80 && display_save_state; i++)
        Display_ExportPoll(front, 11, 1, 354 + i);
    assert(!display_save_state && display_save_count == 1 && connected && starts == 2);
    assert(Display_ExportRequest(&f, 500, 11));
    Display_ExportPoll(front, 11, 1, 2101);
    assert(!display_save_state && display_save_errors == 1 && connected);
    sd_enabled = 1;
    display_archive.last_id = 7;
    Display_ExportInit(disk, copy);
    assert(display_save_count == 7);
    assert(Display_ExportRequest(&f, 3000, 11));
    Display_ExportPoll(front, 12, 1, 3001);
    Display_ExportPoll(front, 12, 1, 3251);
    for (i = 0; i < 100 && display_save_state; i++)
        Display_ExportPoll(front, 12, 1, 3252 + i);
    assert(display_save_count == 8 && display_archive.last_id == 8 && display_save_state == 0 &&
           connected);
    puts(
        "PASS export: real present barrier, frozen pixels, detach delay, duplicate guard, completed pair, SD commit and timeout recovery");
    return 0;
}
