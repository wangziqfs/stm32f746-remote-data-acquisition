/* 与ST原生MSC存储接口相同的函数签名。 */
#include "usbd_core.h"

typedef struct
{
    int8_t (*Init)(uint8_t);
    int8_t (*GetCapacity)(uint8_t, uint32_t *, uint16_t *);
    int8_t (*IsReady)(uint8_t);
    int8_t (*IsWriteProtected)(uint8_t);
    int8_t (*Read)(uint8_t, uint8_t *, uint32_t, uint16_t);
    int8_t (*Write)(uint8_t, uint8_t *, uint32_t, uint16_t);
    int8_t (*GetMaxLun)(void);
    int8_t *pInquiry;
} USBD_StorageTypeDef;

extern USBD_ClassTypeDef USBD_MSC;
#define USBD_MSC_CLASS (&USBD_MSC)
int USBD_MSC_RegisterStorage(USBD_HandleTypeDef *, USBD_StorageTypeDef *);
