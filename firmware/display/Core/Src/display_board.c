/* 仅配置硬件与触摸输入，不替用户创建、移动或绘制界面控件。 */
#include "display_board.h"
#include "main.h"
#include <string.h>
volatile uint32_t display_fault;

/* SDRAM在0xC0000000按普通不可缓存内存访问；关闭D-cache、启用I-cache。 */
void Display_BoardPrepare(void)
{
    MPU_Region_InitTypeDef r;
    memset(&r, 0, sizeof(r));
    HAL_MPU_Disable();
    r.Enable = MPU_REGION_ENABLE;
    r.Number = MPU_REGION_NUMBER0;
    r.BaseAddress = 0xC0000000u;
    r.Size = MPU_REGION_SIZE_8MB;
    r.AccessPermission = MPU_REGION_FULL_ACCESS;
    r.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    r.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    r.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    r.TypeExtField = MPU_TEX_LEVEL1;
    r.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    HAL_MPU_ConfigRegion(&r);
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
    if (SCB->CCR & SCB_CCR_DC_Msk)
        SCB_DisableDCache();
    SCB_EnableICache();
}

/* GUI分配前抽样检查显存、GUI堆、截图及RAM盘首尾；不是全SDRAM逐位测试。 */
int Display_SdramCheck(void)
{
    static const uint32_t addresses[] = {0xC0000000u, 0xC003FC00u, 0xC0080000u,
                                         0xC0100000u, 0xC017FFFCu, 0xC0180000u,
                                         0xC01BFBFCu, 0xC0200000u, 0xC05FFFFCu};
    unsigned i;
    volatile uint32_t *p;
    for (i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++)
    {
        p = (volatile uint32_t *)addresses[i];
        *p = 0xA5310000u + i;
    }
    __DSB();
    for (i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++)
    {
        p = (volatile uint32_t *)addresses[i];
        if (*p != 0xA5310000u + i)
            return 0;
        *p = 0;
    }
    return 1;
}

/* 故障时保留明确代码并停止；不让默认空Error_Handler继续执行错误硬件状态。 */
void Display_Fatal(uint32_t code)
{
    display_fault = code;
    __disable_irq();
    for (;;)
    {
    }
}
