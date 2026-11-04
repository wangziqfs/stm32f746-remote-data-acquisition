/* OS测试的最小同步对象接口；互斥锁与信号量保持不同种类。 */
#include <stdint.h>
typedef void *osMutexId;
typedef void *osSemaphoreId;
#define osWaitForever 0xffffffffu
#define osMutexDef(n) int n = 1
#define osMutex(n) (&n)
#define osSemaphoreDef(n) int n = 2
#define osSemaphore(n) (&n)
uint32_t osKernelSysTick(void);
void osDelay(int);
osMutexId osMutexCreate(const void *);
osSemaphoreId osSemaphoreCreate(const void *, int);
int osMutexRelease(osMutexId);
int osMutexWait(osMutexId, uint32_t);
int osSemaphoreRelease(osSemaphoreId);
int osSemaphoreWait(osSemaphoreId, uint32_t);
void *osThreadGetId(void);
