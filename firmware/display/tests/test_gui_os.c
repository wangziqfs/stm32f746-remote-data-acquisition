/* 执行实际GUI_X_OS；若错误地用互斥锁API释放信号量，事件不会唤醒。 */
#include <assert.h>
#include <stdio.h>
#include "../Middlewares/ST/STemWin/OS/GUI_X_OS.c"
static int mutex_token, semaphore_token, available, wrong_release;

uint32_t osKernelSysTick(void)
{
    return 123;
}

void osDelay(int n)
{
    (void)n;
}

osMutexId osMutexCreate(const void *p)
{
    (void)p;
    return &mutex_token;
}

osSemaphoreId osSemaphoreCreate(const void *p, int n)
{
    (void)p;
    available = n;
    return &semaphore_token;
}

int osMutexRelease(osMutexId p)
{
    if (p != &mutex_token)
    {
        wrong_release++;
        return -1;
    }
    return 0;
}

int osMutexWait(osMutexId p, uint32_t t)
{
    assert(p == &mutex_token && t == osWaitForever);
    return 0;
}

int osSemaphoreRelease(osSemaphoreId p)
{
    assert(p == &semaphore_token);
    available++;
    return 0;
}

int osSemaphoreWait(osSemaphoreId p, uint32_t t)
{
    assert(p == &semaphore_token && t == osWaitForever);
    if (!available)
        return -1;
    available--;
    return 0;
}

void *osThreadGetId(void)
{
    return (void *)1;
}

int main(void)
{
    GUI_X_InitOS();
    GUI_X_Lock();
    GUI_X_Unlock();
    GUI_X_WaitEvent();
    assert(available == 0);
    GUI_X_SignalEvent();
    assert(available == 1 && wrong_release == 0);
    GUI_X_WaitEvent();
    assert(available == 0);
    assert(GUI_X_GetTime() == 123);
    puts("PASS GUI OS: real event semaphore wakes without mutex misuse");
    return 0;
}
