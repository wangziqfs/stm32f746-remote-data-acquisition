/* 验收版回归：旧动作8不应再切入本地演示，且不得产生控制命令。 */
#include "scope_core.h"
#include <assert.h>

int main(void)
{
    ScopeModel m;
    unsigned char c;
    Scope_ModelInit(&m);
    assert(!Scope_Action(&m, 8, 0));
    assert(!Scope_NextCommand(&m, &c));
    return 0;
}
