/**
  ******************************************************************************
  * @file    GUI_App.c
  * @author  MCD Application Team
  * @brief   用户两图界面与真实协议后台调度  
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright © 2018 STMicroelectronics International N.V. 
  * All rights reserved.</center></h2>
  *
  * Redistribution and use in source and binary forms, with or without 
  * modification, are permitted, provided that the following conditions are met:
  *
  * 1. Redistribution of source code must retain the above copyright notice, 
  *    this list of conditions and the following disclaimer.
  * 2. Redistributions in binary form must reproduce the above copyright notice,
  *    this list of conditions and the following disclaimer in the documentation
  *    and/or other materials provided with the distribution.
  * 3. Neither the name of STMicroelectronics nor the names of other 
  *    contributors to this software may be used to endorse or promote products 
  *    derived from this software without specific written permission.
  * 4. This software, including modifications and/or derivative works of this 
  *    software, must execute solely and exclusively on microcontroller or
  *    microprocessor devices manufactured by or for STMicroelectronics.
  * 5. Redistribution and use of this software other than as permitted under 
  *    this license is void and will automatically terminate your rights under 
  *    this license. 
  *
  * THIS SOFTWARE IS PROVIDED BY STMICROELECTRONICS AND CONTRIBUTORS "AS IS" 
  * AND ANY EXPRESS, IMPLIED OR STATUTORY WARRANTIES, INCLUDING, BUT NOT 
  * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A 
  * PARTICULAR PURPOSE AND NON-INFRINGEMENT OF THIRD PARTY INTELLECTUAL PROPERTY
  * RIGHTS ARE DISCLAIMED TO THE FULLEST EXTENT PERMITTED BY LAW. IN NO EVENT 
  * SHALL STMICROELECTRONICS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
  * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
  * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, 
  * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF 
  * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING 
  * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
  * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
  *
  ******************************************************************************
  */
/* 用户页面与底层的接合入口，页面控件仍由用户在GUIBuilder编辑。 */
#include "GUI_App.h"
#include "GUI.h"
#include "DIALOG.h"
#include "display_backend.h"
#include "display_board.h"
#include "cmsis_os.h"
/* 保存区独立于两块显存与GUI堆，使用8MiB SDRAM内的空闲区域。 */
#include "display_export.h"
#include "main.h"
extern volatile uint32_t display_presented_frames;
extern int Display_FrameReady(void);
extern WM_HWIN CreateWindow(void);

void GRAPHICS_MainTask(void)
{
    /* 接收已在默认任务启动；此处仅创建用户保留的窗口，不生成演示样本。 */
    Display_TouchInit();
    if (!CreateWindow())
        Display_Fatal(0x302);
    Display_ExportInit((uint8_t *)0xC0200000u, (uint16_t *)0xC0180000u);
    display_stage = 3;
    for (;;)
    {
        uint8_t saving;
        Display_BackendPoll();
        Display_TouchPoll();
        GUI_Exec();
        /* GUI完整执行后等行中断确认前台，再保存；导出状态机不会停止UART后台。 */
        saving = display_save_state;
        {
            uint32_t front, presented, key;
            int settled;
            const uint16_t *pixels;
            /* 三个状态须原子读取，防止行中断刚好交换后，旧地址配上新计数导致图数错帧。 */
            key = __get_PRIMASK();
            __disable_irq();
            front = LTDC_Layer1->CFBAR;
            presented = display_presented_frames;
            settled = Display_FrameReady();
            __set_PRIMASK(key);
            pixels =
                (front == 0xC0000000u || front == 0xC003FC00u) ? (const uint16_t *)front : NULL;
            Display_ExportPoll(pixels, presented, settled, HAL_GetTick());
        }
        if (saving && !display_save_state)
            Display_OnModel(Display_GetModel(), HAL_GetTick());
        osDelay(1);
    }
}
