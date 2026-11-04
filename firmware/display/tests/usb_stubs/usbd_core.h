/* USB栈外部替身只记录状态，实际存储回调仍执行生产代码。 */
#ifndef TEST_USBD_CORE_H
#define TEST_USBD_CORE_H
#include <stdint.h>

typedef struct
{
    int value;
} USBD_ClassTypeDef;

typedef struct
{
    int value;
} USBD_DescriptorsTypeDef;

typedef struct
{
    USBD_ClassTypeDef *pClass;
} USBD_HandleTypeDef;

#define USBD_OK 0
int USBD_Init(USBD_HandleTypeDef *, USBD_DescriptorsTypeDef *, int);
int USBD_RegisterClass(USBD_HandleTypeDef *, USBD_ClassTypeDef *);
int USBD_Start(USBD_HandleTypeDef *);
int USBD_Stop(USBD_HandleTypeDef *);
int USBD_DeInit(USBD_HandleTypeDef *);
int USBD_LL_DeInit(USBD_HandleTypeDef *);
#define OTG_FS_IRQn 67
void HAL_NVIC_EnableIRQ(int);
void HAL_NVIC_DisableIRQ(int);
#endif
