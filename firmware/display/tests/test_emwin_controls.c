/* 回归测试：直接选择任意目标时基只发一个命令，离线/等待拒绝；Vpp来自50点窗口。 */
#include "scope_core.h"
#include <assert.h>

int main(void)
{
    ScopeModel m;
    unsigned char cmd;
    unsigned short a[50] = {0};
    Scope_ModelInit(&m);
    assert(!Scope_SelectTime(&m, 1000, 0));
    m.have_frame = m.known = 1;
    m.frame.config.mask = 31;
    m.frame.config.timebase_us = 10000;
    m.last_data_ms = 10;
    assert(Scope_SelectTime(&m, 1000, 11));
    assert(Scope_NextCommand(&m, &cmd) && cmd == 'H');
    assert(!Scope_SelectTime(&m, 5000, 12));
    Scope_CommandSent(&m, 1, 13);
    m.pending = 0;
    m.frame.config.timebase_us = 1000;
    assert(!Scope_SelectTime(&m, 1000, 14));
    assert(!Scope_SelectTime(&m, 1234, 14));
    a[2] = 3300;
    a[49] = 10;
    assert(Scope_PeakToPeak(a) == 3300);
    return 0;
}
