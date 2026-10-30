/* 中文：使用真实ST USB core，仅替换HAL依赖和日志配置。 */
#ifndef USB_CORE_TEST_CONF
#define USB_CORE_TEST_CONF
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#define USBD_MAX_NUM_INTERFACES 1
#define USBD_MAX_NUM_CONFIGURATION 1
#define USBD_MAX_STR_DESC_SIZ 256
#define USBD_SUPPORT_USER_STRING 0
#define USBD_DEBUG_LEVEL 0
#define USBD_memset memset
#define USBD_memcpy memcpy
#define USBD_malloc malloc
#define USBD_free free
#define USBD_UsrLog(...)
#define USBD_ErrLog(...)
#define USBD_DbgLog(...)
#define UNUSED(x) ((void)(x))
#endif
