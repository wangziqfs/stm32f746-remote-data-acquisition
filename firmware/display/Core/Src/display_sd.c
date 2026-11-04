/* SDMMC1四线12MHz与独立DMA，避免CPU中断导致FIFO欠载；HAL等待使用可抢占USB的TIM6时钟。 */
#include "display_sd.h"
#include "main.h"
#include "diskio.h"
/* 线程中的批量存卡在扇区之间继续消费UART，避免卡内编程等待积压接收。 */
#include "display_backend.h"
#include <string.h>
static SD_HandleTypeDef card;
/* SD DMA2不能访问DTCM；专用512字节SRAM与UART的8KiB区域相邻但不重叠。 */
#pragma data_alignment = 32
#pragma location = ".sd_dma"
static uint32_t bounce[128];
static DMA_HandleTypeDef rx_dma, tx_dma;
static volatile int dma_result;
static uint8_t initialized, dma_configured;
ScopeArchive display_archive;
volatile uint32_t display_sd_status, display_sd_blocks, display_sd_error;
volatile uint8_t display_sd_usb_owned;
uint8_t display_sd_boot[512];
/* 保留第一次传输失败，防止FatFs关闭文件时的后续错误覆盖根因。 */
volatile uint32_t display_sd_first_error, display_sd_fail_sector, display_sd_fail_status,
    display_sd_fail_op, display_sd_fail_stage, display_sd_last_cardstate, display_sd_fail_sta,
    display_sd_fail_elapsed, display_sd_busy_max_ms;

static int present(void)
{
    return HAL_GPIO_ReadPin(uSD_Detect_GPIO_Port, uSD_Detect_Pin) == GPIO_PIN_RESET;
}

/* 只配置SD专用引脚PC8..12和PD2，保留USART6 PC6/PC7及触摸、LCD。 */
void HAL_SD_MspInit(SD_HandleTypeDef *h)
{
    GPIO_InitTypeDef g = {0};
    if (h->Instance != SDMMC1)
        return;
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_SDMMC1_CLK_ENABLE();
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    g.Alternate = GPIO_AF12_SDMMC1;
    HAL_GPIO_Init(GPIOC, &g);
    g.Pin = GPIO_PIN_2;
    HAL_GPIO_Init(GPIOD, &g);
    /* 参考同版本ST板级DMA配置，Stream3接收、Stream6发送，UART使用Stream1。 */
    __HAL_RCC_DMA2_CLK_ENABLE();
    rx_dma.Instance = DMA2_Stream3;
    rx_dma.Init.Channel = DMA_CHANNEL_4;
    rx_dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    rx_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    rx_dma.Init.MemInc = DMA_MINC_ENABLE;
    rx_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    rx_dma.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
    rx_dma.Init.Mode = DMA_PFCTRL;
    rx_dma.Init.Priority = DMA_PRIORITY_VERY_HIGH;
    rx_dma.Init.FIFOMode = DMA_FIFOMODE_ENABLE;
    rx_dma.Init.FIFOThreshold = DMA_FIFO_THRESHOLD_FULL;
    rx_dma.Init.MemBurst = DMA_MBURST_INC4;
    rx_dma.Init.PeriphBurst = DMA_PBURST_INC4;
    tx_dma = rx_dma;
    tx_dma.Instance = DMA2_Stream6;
    tx_dma.Init.Direction = DMA_MEMORY_TO_PERIPH;
    if (HAL_DMA_Init(&rx_dma) != HAL_OK || HAL_DMA_Init(&tx_dma) != HAL_OK)
    {
        display_sd_error = 0x80000001u;
        return;
    }
    __HAL_LINKDMA(h, hdmarx, rx_dma);
    __HAL_LINKDMA(h, hdmatx, tx_dma);
    dma_configured = 1;
    /* DMA和SDMMC完成中断均能抢占USB，USB回调可等待传输而不死锁。 */
    HAL_NVIC_SetPriority(DMA2_Stream3_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream3_IRQn);
    HAL_NVIC_SetPriority(DMA2_Stream6_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream6_IRQn);
    HAL_NVIC_SetPriority(SDMMC1_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(SDMMC1_IRQn);
}

/* 实测本卡正常编程忙超过150ms，放宽到有界1秒；保留最长实际忙时间。 */
static int wait_ready(void)
{
    uint32_t start = HAL_GetTick();
    while (present() && (uint32_t)(HAL_GetTick() - start) < 1000u)
    {
        display_sd_last_cardstate = HAL_SD_GetCardState(&card);
        if (display_sd_last_cardstate == HAL_SD_CARD_TRANSFER)
        {
            uint32_t elapsed = HAL_GetTick() - start;
            if (elapsed > display_sd_busy_max_ms)
                display_sd_busy_max_ms = elapsed;
            return 1;
        }
    }
    return 0;
}

/* 始终经对齐512字节缓冲搬运，FatFs和USB的字节指针不必四字节对齐。 */
static int transfer(uint8_t *data, uint32_t sector, uint32_t count, int writing)
{
    uint32_t i;
    if (!initialized || !present() || !count || sector >= display_sd_blocks ||
        count > display_sd_blocks - sector)
        return 0;
    for (i = 0; i < count; i++)
    {
        HAL_StatusTypeDef e;
        uint32_t began = HAL_GetTick();
        int ready;
        dma_result = 0;
        if (writing)
        {
            memcpy(bounce, data + i * 512u, 512);
            __DSB();
            e = HAL_SD_WriteBlocks_DMA(&card, (uint8_t *)bounce, sector + i, 1);
        }
        else
            e = HAL_SD_ReadBlocks_DMA(&card, (uint8_t *)bounce, sector + i, 1);
        while (e == HAL_OK && dma_result == 0 && (uint32_t)(HAL_GetTick() - began) < 200u)
        {
        }
        if (e == HAL_OK && dma_result != 1)
            e = dma_result < 0 ? HAL_ERROR : HAL_TIMEOUT;
        ready = e == HAL_OK ? wait_ready() : 0;
        if (e != HAL_OK || !ready)
        {
            display_sd_error = HAL_SD_GetError(&card);
            if (!display_sd_fail_status)
            {
                display_sd_first_error = display_sd_error;
                display_sd_fail_sector = sector + i;
                display_sd_fail_status = e == HAL_OK ? HAL_TIMEOUT : e;
                display_sd_fail_op = (uint32_t)writing;
                display_sd_fail_stage = e == HAL_OK ? 2 : 1;
                display_sd_fail_sta = SDMMC1->STA;
                display_sd_fail_elapsed = HAL_GetTick() - began;
            }
            /* 旧HAL的Abort可能清空DMA链接；先标为不可用，禁止f_close或USB后的再次DMA访问。 */
            initialized = 0;
            display_sd_status = 6;
            HAL_SD_Abort(&card);
            return 0;
        }
        /* 完成中断后确认DMA写入已可见，再消费收到的扇区。 */
        __DSB();
        if (!writing)
            memcpy(data + i * 512u, bounce, 512);
        if (__get_IPSR() == 0u)
            Display_BackendPoll();
    }
    return 1;
}

/* 首次启动只识卡、读MBR和扫描目录，不创建/格式化/删除任何内容。 */
int Display_SDInit(void)
{
    display_sd_usb_owned = 0;
    initialized = 0;
    dma_configured = 0;
    display_sd_error = 0;
    if (!present())
    {
        display_sd_status = 1;
        return 0;
    }
    /* USB回调里SD超时必须能推进；TIM6只做HAL计时，优先级5可抢占USB7。 */
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 5, 0);
    memset(&card, 0, sizeof(card));
    card.Instance = SDMMC1;
    card.Init.ClockEdge = SDMMC_CLOCK_EDGE_RISING;
    card.Init.ClockBypass = SDMMC_CLOCK_BYPASS_DISABLE;
    card.Init.ClockPowerSave = SDMMC_CLOCK_POWER_SAVE_DISABLE;
    card.Init.BusWide = SDMMC_BUS_WIDE_1B;
    card.Init.HardwareFlowControl = SDMMC_HARDWARE_FLOW_CONTROL_DISABLE;
    card.Init.ClockDiv = 2;
    if (HAL_SD_Init(&card) != HAL_OK || !dma_configured ||
        HAL_SD_ConfigWideBusOperation(&card, SDMMC_BUS_WIDE_4B) != HAL_OK)
    {
        display_sd_status = 2;
        display_sd_error = HAL_SD_GetError(&card);
        return 0;
    }
    initialized = 1;
    display_sd_blocks = card.SdCard.LogBlockNbr;
    if (!transfer(display_sd_boot, 0, 1, 0))
    {
        display_sd_status = 2;
        return 0;
    }
    if (!Scope_ArchiveInit(&display_archive))
    {
        display_sd_status = 3;
        display_sd_error = display_archive.error;
        return 0;
    }
    display_sd_status = 4;
    return 1;
}

int Display_SDAvailable(void)
{
    return initialized && present() && display_sd_status == 4;
}

int Display_SDBegin(const ScopeStorage *s)
{
    if (display_sd_usb_owned || !Display_SDAvailable())
        return 0;
    if (!Scope_ArchiveBegin(&display_archive, s))
    {
        display_sd_status = 6;
        display_sd_error = display_archive.error;
        return 0;
    }
    display_sd_status = 5;
    return 1;
}

void Display_SDPoll(void)
{
    if (display_sd_status != 5)
        return;
    Scope_ArchivePoll(&display_archive);
    if (!display_archive.busy)
    {
        display_sd_error = display_archive.error;
        display_sd_status = display_archive.error == FR_OK ? 4u : 6u;
    }
}

void Display_SDUsbOwn(int enabled)
{
    display_sd_usb_owned = (uint8_t)(enabled != 0);
}

int Display_SDUsbRead(uint8_t *p, uint32_t sector, uint16_t count)
{
    return display_sd_usb_owned && Display_SDAvailable() && transfer(p, sector, count, 0);
}

/* 仅唯一GUI任务的FatFs访问这些入口；USB拥有卡时拒绝文件系统读写。 */
DSTATUS disk_initialize(BYTE drive)
{
    return !drive && initialized && present() ? 0 : STA_NOINIT;
}

DSTATUS disk_status(BYTE drive)
{
    return disk_initialize(drive);
}

DRESULT disk_read(BYTE drive, BYTE *p, DWORD sector, UINT count)
{
    if (drive || display_sd_usb_owned)
        return RES_NOTRDY;
    return transfer(p, sector, count, 0) ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE drive, const BYTE *p, DWORD sector, UINT count)
{
    if (drive || display_sd_usb_owned)
        return RES_WRPRT;
    return transfer((uint8_t *)p, sector, count, 1) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE drive, BYTE op, void *p)
{
    if (drive || !initialized || display_sd_usb_owned)
        return RES_NOTRDY;
    if (op == CTRL_SYNC)
        return wait_ready() ? RES_OK : RES_ERROR;
    if (op == GET_SECTOR_COUNT)
    {
        *(DWORD *)p = display_sd_blocks;
        return RES_OK;
    }
    if (op == GET_SECTOR_SIZE)
    {
        *(WORD *)p = 512;
        return RES_OK;
    }
    if (op == GET_BLOCK_SIZE)
    {
        *(DWORD *)p = 1;
        return RES_OK;
    }
    return RES_PARERR;
}

/* 中断只维护HAL DMA与完成状态，不调用GUI、FatFs或RTOS同步API。 */
void DMA2_Stream3_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&rx_dma);
}

void DMA2_Stream6_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&tx_dma);
}

void SDMMC1_IRQHandler(void)
{
    HAL_SD_IRQHandler(&card);
}

void HAL_SD_RxCpltCallback(SD_HandleTypeDef *h)
{
    if (h == &card)
        dma_result = 1;
}

void HAL_SD_TxCpltCallback(SD_HandleTypeDef *h)
{
    if (h == &card)
        dma_result = 1;
}

void HAL_SD_ErrorCallback(SD_HandleTypeDef *h)
{
    if (h == &card)
        dma_result = -1;
}
