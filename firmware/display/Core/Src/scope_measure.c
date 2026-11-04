/* 频率由同一帧内上升沿间距求平均；只统计两端均可见的完整脉冲。 */
#include "scope_measure.h"
#include <string.h>

/* 边沿位置采用1/1024采样间隔；模拟线性插值改善量化，但不代表提高ADC精度。 */
static uint32_t frequency(const uint32_t *edges, unsigned count, uint16_t dt)
{
    uint32_t mean, delta;
    unsigned i;
    if (count < 2 || !dt)
        return 0;
    mean = (edges[count - 1] - edges[0]) / (count - 1);
    /* 每周期至少四点；明显接近采样极限或周期不一致时不报告可信频率。 */
    if (mean < 4096u)
        return 0;
    for (i = 1; i < count; i++)
    {
        delta = edges[i] - edges[i - 1];
        if (delta + mean / 4u + 1024u < mean || delta > mean + mean / 4u + 1024u)
            return 0;
    }
    return (uint32_t)((1000000000ULL * 1024u * (count - 1)) /
                      ((uint64_t)(edges[count - 1] - edges[0]) * dt));
}

void Scope_Measure(const ScopeFrame *f, ScopeMeasurements *m)
{
    unsigned ch, i, n;
    uint32_t edges[SCOPE_POINTS];
    memset(m, 0, sizeof(*m));
    if (!f || !f->period_us)
        return;
    for (ch = 0; ch < 2; ch++)
    {
        ScopeAnalogMeasure *a = &m->analog[ch];
        uint16_t mid, hyst, lo, hi;
        int armed = 0, candidate = 0;
        uint32_t crossing = 0;
        if (!(f->config.mask & (1u << ch)))
            continue;
        a->enabled = 1;
        a->minimum_mv = a->maximum_mv = f->analog[ch][0];
        for (i = 1; i < SCOPE_POINTS; i++)
        {
            if (f->analog[ch][i] < a->minimum_mv)
                a->minimum_mv = f->analog[ch][i];
            if (f->analog[ch][i] > a->maximum_mv)
                a->maximum_mv = f->analog[ch][i];
        }
        a->vpp_mv = (uint16_t)(a->maximum_mv - a->minimum_mv);
        /* 低于40mV的波动视为低幅/噪声，不强行测频。 */
        if (a->vpp_mv < 40u)
            continue;
        mid = (uint16_t)(a->minimum_mv + a->vpp_mv / 2);
        hyst = (uint16_t)(a->vpp_mv / 10);
        if (hyst < 10)
            hyst = 10;
        lo = (uint16_t)(mid - hyst);
        hi = (uint16_t)(mid + hyst);
        n = 0;
        for (i = 0; i < SCOPE_POINTS; i++)
        {
            uint16_t value = f->analog[ch][i];
            if (value <= lo)
            {
                armed = 1;
                candidate = 0;
            }
            if (armed && i && value >= mid && f->analog[ch][i - 1] < mid)
            {
                uint32_t rise = value - f->analog[ch][i - 1];
                crossing =
                    (i - 1) * 1024u + ((uint32_t)(mid - f->analog[ch][i - 1]) * 1024u) / rise;
                candidate = 1;
            }
            if (candidate && value < mid)
                candidate = 0;
            if (armed && candidate && value >= hi)
            {
                edges[n++] = crossing;
                armed = 0;
                candidate = 0;
            }
        }
        a->frequency_millihz = frequency(edges, n, f->period_us);
        a->frequency_valid = (uint8_t)(a->frequency_millihz != 0);
    }
    for (ch = 0; ch < 3; ch++)
    {
        ScopeDigitalMeasure *d = &m->digital[ch];
        unsigned start = 0, runs[2] = {0, 0};
        uint32_t lengths[2] = {0, 0};
        int seen = 0;
        if (!(f->config.mask & (1u << (ch + 2))))
            continue;
        d->enabled = 1;
        n = 0;
        for (i = 1; i < SCOPE_POINTS; i++)
        {
            unsigned before = (f->digital[i - 1] >> ch) & 1u, now = (f->digital[i] >> ch) & 1u;
            if (before == now)
                continue;
            if (now)
                edges[n++] = i * 1024u;
            /* 首次边沿之前和最后边沿之后的片段均可能截断，不计入脉宽。 */
            if (seen)
            {
                lengths[before] += i - start;
                runs[before]++;
            }
            start = i;
            seen = 1;
        }
        d->frequency_millihz = frequency(edges, n, f->period_us);
        d->frequency_valid = (uint8_t)(d->frequency_millihz != 0);
        if (runs[1])
        {
            d->high_ns = (uint32_t)(((uint64_t)lengths[1] * f->period_us * 1000u) / runs[1]);
            d->high_valid = 1;
        }
        if (runs[0])
        {
            d->low_ns = (uint32_t)(((uint64_t)lengths[0] * f->period_us * 1000u) / runs[0]);
            d->low_valid = 1;
        }
    }
}
