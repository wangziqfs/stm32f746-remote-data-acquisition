/* 直接执行ST原生core，重现未枚举和重复清理的空指针风险及HAL失败吞没。 */
#include "usbd_core.h"
#include <assert.h>
#include <stdio.h>
static USBD_StatusTypeDef fail;
static unsigned cleaned, stopped;

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *d)
{
    (void)d;
    return fail;
}

USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *d)
{
    (void)d;
    return fail;
}

USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *d)
{
    (void)d;
    stopped++;
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *d)
{
    (void)d;
    return USBD_OK;
}

static uint8_t cleanup(USBD_HandleTypeDef *d, uint8_t cfg)
{
    (void)cfg;
    assert(d->pClassData);
    cleaned++;
    d->pClassData = NULL;
    return USBD_OK;
}

int main(void)
{
    USBD_HandleTypeDef d;
    USBD_ClassTypeDef c;
    memset(&d, 0, sizeof(d));
    memset(&c, 0, sizeof(c));
    c.DeInit = cleanup;
    fail = USBD_FAIL;
    assert(USBD_Init(&d, NULL, 0) == USBD_FAIL);
    assert(USBD_Start(&d) == USBD_FAIL);
    fail = USBD_OK;
    assert(USBD_Init(&d, NULL, 0) == USBD_OK);
    d.pClass = &c;
    /* 主机在未配置状态发取消配置，也不能清理不存在的对象。 */
    assert(USBD_ClrClassConfig(&d, 0) == USBD_OK);
    /* 未接USB线时MSC对象还不存在，也必须能安全保存及重连。 */
    assert(USBD_Stop(&d) == USBD_OK);
    assert(USBD_DeInit(&d) == USBD_OK);
    assert(cleaned == 0 && stopped == 2);
    d.pClassData = &c;
    assert(USBD_Stop(&d) == USBD_OK);
    assert(USBD_DeInit(&d) == USBD_OK);
    assert(cleaned == 1);
    d.pClass = NULL;
    assert(USBD_DeInit(&d) == USBD_OK);
    puts(
        "PASS real ST USB core: HAL failure propagation, unconfigured detach and exactly-once class cleanup");
    return 0;
}

/* 本用例不走EP0控制传输，任何意外进入均失败；函数签名来自实际ST头文件。 */
void USBD_ParseSetupRequest(USBD_SetupReqTypedef *req, uint8_t *pdata)
{
    (void)req;
    (void)pdata;
    assert(!"unexpected control transfer in lifecycle test");
}

USBD_StatusTypeDef USBD_StdDevReq(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req)
{
    (void)pdev;
    (void)req;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_StdItfReq(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req)
{
    (void)pdev;
    (void)req;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_StdEPReq(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req)
{
    (void)pdev;
    (void)req;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
    (void)pdev;
    (void)ep_addr;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_CtlContinueRx(USBD_HandleTypeDef *pdev, uint8_t *pbuf, uint16_t len)
{
    (void)pdev;
    (void)pbuf;
    (void)len;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_CtlSendStatus(USBD_HandleTypeDef *pdev)
{
    (void)pdev;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_CtlContinueSendData(USBD_HandleTypeDef *pdev, uint8_t *pbuf, uint16_t len)
{
    (void)pdev;
    (void)pbuf;
    (void)len;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *pdev, uint8_t ep_addr, uint8_t *pbuf,
                                          uint16_t size)
{
    (void)pdev;
    (void)ep_addr;
    (void)pbuf;
    (void)size;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_CtlReceiveStatus(USBD_HandleTypeDef *pdev)
{
    (void)pdev;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr, uint8_t ep_type,
                                  uint16_t ep_mps)
{
    (void)pdev;
    (void)ep_addr;
    (void)ep_type;
    (void)ep_mps;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *pdev, uint8_t ep_addr)
{
    (void)pdev;
    (void)ep_addr;
    assert(!"unexpected control transfer in lifecycle test");
    return 0;
}

void USBD_CtlError(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req)
{
    (void)pdev;
    (void)req;
    assert(!"unexpected control transfer in lifecycle test");
}
