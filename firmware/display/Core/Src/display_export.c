/* 文件始终使用冻结帧和其对应的真实前台截图；UART后台可继续接收。 */
#include "display_export.h"
#include "display_usb.h"
#include <string.h>
/* RAM生成同帧文件后，再落卡持久保存；USB写卡全程互斥。 */
#include "display_sd.h"

static int resume_usb(void)
{
    return Display_SDAvailable() ? Display_UsbStartCard() : Display_UsbStart(&display_storage);
}

ScopeStorage display_storage;
ScopeFrame display_saved_frame;
volatile uint32_t display_save_count, display_save_errors;
volatile uint8_t display_save_state;
static uint16_t *image;
static uint32_t started, previous_present, captured_ms;

void Display_ExportInit(uint8_t *disk, uint16_t *screenshot)
{
    image = screenshot;
    display_save_count = display_save_errors = 0;
    display_save_state = 0;
    Scope_StorageInit(&display_storage, disk);
    if (Display_SDInit())
        display_save_count = display_archive.last_id;
    if (!resume_usb())
        display_save_errors++;
}

int Display_ExportRequest(const ScopeFrame *frame, uint32_t now, uint32_t presented)
{
    if (display_save_state || !frame || !frame->period_us || !frame->config.mask)
        return 0;
    display_saved_frame = *frame;
    captured_ms = started = now;
    previous_present = presented;
    display_save_state = 1;
    return 1;
}

void Display_ExportPoll(const uint16_t *front, uint32_t presented, int settled, uint32_t now)
{
    if (display_save_state == 1)
    {
        /* 按键释放导致一次完整重绘；等其真正换到前台后才复制，不能抓正在写的后台缓冲。 */
        if (settled && presented != previous_present && front)
        {
            memcpy(image, front, SCOPE_SCREEN_WIDTH * SCOPE_SCREEN_HEIGHT * 2u);
            Display_UsbStop();
            started = now;
            display_save_state = 2;
        }
        else if ((uint32_t)(now - started) > 1500u)
        {
            display_save_errors++;
            display_save_state = 0;
        }
    }
    else if (display_save_state == 2 && (uint32_t)(now - started) >= 250u)
    {
        if (Scope_StorageBegin(&display_storage, &display_saved_frame, image,
                               display_save_count + 1u, captured_ms))
            display_save_state = 3;
        else
        {
            display_save_errors++;
            display_save_state = 0;
            resume_usb();
        }
    }
    else if (display_save_state == 3)
    {
        Scope_StorageStep(&display_storage);
        if (!display_storage.busy)
        {
            if (Display_SDAvailable() && Display_SDBegin(&display_storage))
                display_save_state = 4;
            else
            {
                display_save_count++;
                display_save_state = 0;
                if (display_sd_status == 6)
                    display_save_errors++;
                if (!resume_usb())
                    display_save_errors++;
            }
        }
    }
    else if (display_save_state == 4)
    {
        Display_SDPoll();
        if (display_sd_status != 5)
        {
            display_save_count++;
            display_save_state = 0;
            if (display_sd_status != 4)
                display_save_errors++;
            if (!resume_usb())
                display_save_errors++;
        }
    }
}
