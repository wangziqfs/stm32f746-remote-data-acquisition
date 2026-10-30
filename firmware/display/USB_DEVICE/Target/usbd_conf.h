/* 中文：USB Device MSC只读导出配置；所有内存来自静态池，不在USB中断里申请RTOS堆。 */
#ifndef USBD_CONF_H
#define USBD_CONF_H
#include "stm32f7xx_hal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define USBD_MAX_NUM_INTERFACES 1
#define USBD_MAX_NUM_CONFIGURATION 1
#define USBD_MAX_STR_DESC_SIZ 256
#define USBD_SUPPORT_USER_STRING 0
#define USBD_SELF_POWERED 1
#define USBD_DEBUG_LEVEL 0
#define MSC_MEDIA_PACKET 512
void *Display_UsbAllocate(uint32_t size);
void Display_UsbFree(void *pointer);
#define USBD_malloc Display_UsbAllocate
#define USBD_free Display_UsbFree
#define USBD_memset memset
#define USBD_memcpy memcpy
#define USBD_UsrLog(...)
#define USBD_ErrLog(...)
#define USBD_DbgLog(...)
#endif
