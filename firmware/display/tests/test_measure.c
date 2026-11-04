/* 用已知采样波形验证测量，不把测试数据编入板上固件。 */
#include "scope_measure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    ScopeFrame f;
    ScopeMeasurements m;
    unsigned i, ch;
    memset(&f, 0, sizeof(f));
    f.config.mask = 31;
    f.config.timebase_us = 1000;
    f.period_us = 20;
    for (i = 0; i < 50; i++)
    {
        f.analog[0][i] = (i % 10 < 5) ? 200 : 3200;
        f.analog[1][i] = 1650;
        f.digital[i] = (i % 10 < 5) ? 0 : 7;
    }
    Scope_Measure(&f, &m);
    assert(m.analog[0].vpp_mv == 3000 && m.analog[0].minimum_mv == 200 &&
           m.analog[0].maximum_mv == 3200);
    assert(m.analog[0].frequency_valid && m.analog[0].frequency_millihz == 5000000);
    assert(!m.analog[1].frequency_valid && m.analog[1].vpp_mv == 0);
    for (ch = 0; ch < 3; ch++)
    {
        assert(m.digital[ch].frequency_valid && m.digital[ch].frequency_millihz == 5000000);
        assert(m.digital[ch].high_valid && m.digital[ch].low_valid);
        assert(m.digital[ch].high_ns == 100000 && m.digital[ch].low_ns == 100000);
    }
    /* 窗口两端截断的电平段不能混入完整脉宽平均值。 */
    for (i = 0; i < 50; i++)
        f.digital[i] = i < 3 ? 7 : (i < 13 ? 0 : (i < 33 ? 7 : 0));
    Scope_Measure(&f, &m);
    assert(!m.digital[0].frequency_valid);
    assert(m.digital[0].high_ns == 400000 && m.digital[0].low_ns == 200000);
    memset(f.digital, 7, 50);
    Scope_Measure(&f, &m);
    assert(!m.digital[0].frequency_valid && !m.digital[0].high_valid && !m.digital[0].low_valid);
    /* 低幅噪声不应产生可信频率；关闭通道必须清除全部结果。 */
    for (i = 0; i < 50; i++)
        f.analog[0][i] = (uint16_t)(1650 + (i % 2) * 10);
    Scope_Measure(&f, &m);
    assert(!m.analog[0].frequency_valid);
    f.config.mask = 0;
    Scope_Measure(&f, &m);
    assert(!m.analog[0].enabled && !m.digital[0].enabled && m.analog[0].vpp_mv == 0);
    /* 三种时基必须按真实采样间隔计算，不能沿用固定20us。 */
    f.config.mask = 31;
    for (i = 0; i < 50; i++)
    {
        f.digital[i] = (i % 10 < 5) ? 0 : 7;
        f.analog[0][i] = (i % 10 < 5) ? 0 : 3300;
    }
    f.period_us = 100;
    f.config.timebase_us = 5000;
    Scope_Measure(&f, &m);
    assert(m.digital[0].frequency_millihz == 1000000 && m.digital[0].high_ns == 500000);
    f.period_us = 200;
    f.config.timebase_us = 10000;
    Scope_Measure(&f, &m);
    assert(m.analog[0].frequency_millihz == 500000);
    /* 无效采样周期不能除零或留下上一帧结果。 */
    f.period_us = 0;
    Scope_Measure(&f, &m);
    assert(!m.digital[0].frequency_valid);
    puts(
        "PASS measure: Vpp, analog hysteresis, frequency, complete pulse widths, DC/noise/off/short window and all timebases");
    return 0;
}
