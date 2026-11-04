/* USB中断只读稳定卷；写保护和读边界由回调及纯业务层双重检查。 */
#include "display_usb.h"
#include "usbd_core.h"
#include "usbd_msc.h"
#include "usbd_desc.h"
#include "main.h"
/* 两种只读后端，SD正常时导出整卡，否则保留旧RAM盘。 */
#include "display_sd.h"
static uint8_t sd_backend;
/* 内存操作显式引用标准声明，不依赖厂商头文件的间接包含。 */
#include <string.h>
static USBD_HandleTypeDef device;
static ScopeStorage *volume;
static uint32_t pool[256];
static uint8_t pool_used;
volatile uint32_t display_usb_reads, display_usb_errors;
volatile uint8_t display_usb_started;

/* 只允许单个MSC类对象，拒绝超出静态池的异常申请。 */
void *Display_UsbAllocate(uint32_t n)
{
    if (n > sizeof(pool) || pool_used)
        return NULL;
    pool_used = 1;
    memset(pool, 0, sizeof(pool));
    return pool;
}

void Display_UsbFree(void *p)
{
    if (p == pool)
        pool_used = 0;
}

static int8_t init(uint8_t lun)
{
    return lun == 0 ? 0 : -1;
}

static int8_t capacity(uint8_t lun, uint32_t *count, uint16_t *size)
{
    if (lun)
        return -1;
    *count = sd_backend ? display_sd_blocks : SCOPE_DISK_SECTORS;
    *size = 512;
    return 0;
}

static int8_t ready(uint8_t lun)
{
    return !lun && (sd_backend ? Display_SDAvailable() : (volume && volume->valid && !volume->busy))
               ? 0
               : -1;
}

static int8_t protect(uint8_t lun)
{
    (void)lun;
    return 1;
}

static int8_t read_blocks(uint8_t lun, uint8_t *p, uint32_t address, uint16_t count)
{
    if (lun || !(sd_backend ? Display_SDUsbRead(p, address, count)
                            : Scope_StorageRead(volume, address, count, p)))
    {
        display_usb_errors++;
        return -1;
    }
    display_usb_reads += count;
    return 0;
}

/* 即使PC忽略写保护并主动写扇区，也始终拒绝，绝不修改采样文件。 */
static int8_t write_blocks(uint8_t lun, uint8_t *p, uint32_t address, uint16_t count)
{
    (void)lun;
    (void)p;
    (void)address;
    (void)count;
    return -1;
}

static int8_t max_lun(void)
{
    return 0;
}

/* 设备名称通用，RAM备用和SD整卡模式均不误称为仅RAM。 */
static int8_t inquiry[36] = {0,   0x80, 2,   2,   31,  0,   0,   0,   'S', 'T', 'M', '3',
                             '2', ' ',  ' ', ' ', 'S', 'C', 'O', 'P', 'E', ' ', 'S', 'T',
                             'O', 'R',  'A', 'G', 'E', ' ', ' ', ' ', '0', '0', '0', '2'};
static USBD_StorageTypeDef operations = {init,        capacity,     ready,   protect,
                                         read_blocks, write_blocks, max_lun, inquiry};

static int start_device(void)
{
    if (display_usb_started)
        return 1;
    /* 初始化和类注册期间禁止USB抢占，完全准备后才允许枚举。 */
    HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
    pool_used = 0;
    memset(&device, 0, sizeof(device));
    if (USBD_Init(&device, &MSC_Desc, 0) != USBD_OK)
        goto fail;
    HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
    if (USBD_RegisterClass(&device, USBD_MSC_CLASS) != USBD_OK ||
        USBD_MSC_RegisterStorage(&device, &operations) != USBD_OK || USBD_Start(&device) != USBD_OK)
        goto fail;
    display_usb_started = 1;
    HAL_NVIC_EnableIRQ(OTG_FS_IRQn);
    return 1;
fail:
    /* 旧版USBD_DeInit无条件解引用pClass，初始化早期失败只能释放底层。 */
    HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
    if (device.pClass)
        USBD_DeInit(&device);
    else
        USBD_LL_DeInit(&device);
    Display_SDUsbOwn(0);
    display_usb_errors++;
    return 0;
}

/* 切换后端只能在USB停止时进行，防止主机缓存旧容量或旧文件系统。 */
int Display_UsbStart(ScopeStorage *s)
{
    if (display_usb_started)
        return !sd_backend;
    if (!s || !s->valid || s->busy)
        return 0;
    volume = s;
    sd_backend = 0;
    Display_SDUsbOwn(0);
    return start_device();
}

int Display_UsbStartCard(void)
{
    if (display_usb_started)
        return sd_backend;
    if (!Display_SDAvailable())
        return 0;
    volume = NULL;
    sd_backend = 1;
    Display_SDUsbOwn(1);
    return start_device();
}

void Display_UsbStop(void)
{
    /* 先屏蔽USB中断，再停端点、撤下拉电阻并释放类对象，避免ISR读到正在重建的盘。 */
    HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
    if (display_usb_started)
    {
        USBD_Stop(&device);
        USBD_DeInit(&device);
        display_usb_started = 0;
    }
    Display_SDUsbOwn(0);
}
