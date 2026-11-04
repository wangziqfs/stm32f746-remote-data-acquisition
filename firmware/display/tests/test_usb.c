/* 验证只读导出实际回调、错误处理和静态类对象池。 */
#include "display_usb.h"
#include "usbd_msc.h"
#include "display_sd.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
USBD_ClassTypeDef USBD_MSC;
USBD_DescriptorsTypeDef MSC_Desc;
static USBD_StorageTypeDef *ops;
static int irq, stops, fail_init, fail_start;
static uint8_t disk[SCOPE_DISK_BYTES];
/* 实际SD卡后端通过独占标志才允许读取，模拟8GB容量。 */
volatile uint32_t display_sd_status, display_sd_blocks = 16000000, display_sd_error;
static int sd_owned;

int Display_SDAvailable(void)
{
    return display_sd_status == 4;
}

void Display_SDUsbOwn(int e)
{
    sd_owned = e;
}

int Display_SDUsbRead(uint8_t *p, uint32_t a, uint16_t n)
{
    if (!sd_owned || a >= display_sd_blocks || n > display_sd_blocks - a)
        return 0;
    memset(p, 0x77, n * 512);
    return 1;
}

void *Display_UsbAllocate(uint32_t);
void Display_UsbFree(void *);

void HAL_NVIC_EnableIRQ(int n)
{
    (void)n;
    irq = 1;
}

void HAL_NVIC_DisableIRQ(int n)
{
    (void)n;
    irq = 0;
}

int USBD_Init(USBD_HandleTypeDef *d, USBD_DescriptorsTypeDef *p, int id)
{
    (void)d;
    (void)p;
    (void)id;
    assert(!irq);
    return fail_init;
}

int USBD_RegisterClass(USBD_HandleTypeDef *d, USBD_ClassTypeDef *c)
{
    d->pClass = c;
    return 0;
}

int USBD_MSC_RegisterStorage(USBD_HandleTypeDef *d, USBD_StorageTypeDef *o)
{
    (void)d;
    ops = o;
    return 0;
}

int USBD_Start(USBD_HandleTypeDef *d)
{
    (void)d;
    assert(!irq);
    return fail_start;
}

int USBD_Stop(USBD_HandleTypeDef *d)
{
    (void)d;
    assert(!irq);
    stops++;
    return 0;
}

int USBD_DeInit(USBD_HandleTypeDef *d)
{
    assert(d->pClass);
    assert(!irq);
    return 0;
}

int USBD_LL_DeInit(USBD_HandleTypeDef *d)
{
    (void)d;
    assert(!irq);
    return 0;
}

int main(void)
{
    ScopeStorage s;
    uint32_t count;
    uint16_t size;
    uint8_t data[512];
    void *p;
    Scope_StorageInit(&s, disk);
    assert(Display_UsbStart(&s) && irq && display_usb_started);
    assert(!ops->GetCapacity(0, &count, &size) && count == 8192 && size == 512);
    assert(ops->IsWriteProtected(0) == 1 && ops->GetMaxLun() == 0);
    assert(!ops->Read(0, data, 0, 1) && !memcmp(data, disk, 512));
    assert(ops->Read(0, data, 8192, 1) < 0);
    assert(ops->Write(0, data, 0, 1) < 0 && disk[0] == 0xeb);
    s.busy = 1;
    assert(ops->IsReady(0) < 0 && ops->Read(0, data, 0, 1) < 0);
    s.busy = 0;
    Display_UsbStop();
    assert(!irq && !display_usb_started && stops == 1);
    assert(Display_UsbStart(&s));
    Display_UsbStop();
    fail_init = 1;
    assert(!Display_UsbStart(&s) && !irq);
    fail_init = 0;
    fail_start = 1;
    assert(!Display_UsbStart(&s) && !irq);
    fail_start = 0;
    p = Display_UsbAllocate(512);
    assert(p && Display_UsbAllocate(512) == NULL);
    Display_UsbFree(p);
    assert(Display_UsbAllocate(1025) == NULL);
    p = Display_UsbAllocate(1024);
    assert(p);
    Display_UsbFree(p);
    display_sd_status = 4;
    assert(Display_UsbStartCard() && sd_owned);
    assert(!ops->GetCapacity(0, &count, &size) && count == 16000000);
    assert(!ops->Read(0, data, 0, 1) && data[0] == 0x77);
    assert(ops->Read(0, data, 16000000, 1) < 0);
    Display_UsbStop();
    assert(!sd_owned);
    puts(
        "PASS USB: RAM/SD read-only storage, ownership, sector bounds, busy rejection, detach/restart, init failure and static allocation");
    return 0;
}
