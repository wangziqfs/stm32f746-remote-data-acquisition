/* 测量模块只分析一帧真实数据；不访问硬件，不跨帧拼接。 */
#ifndef SCOPE_MEASURE_H
#define SCOPE_MEASURE_H
#include "scope_core.h"

typedef struct
{
    /* 频率使用毫赫兹整数，避免嵌入式printf浮点依赖；无效时必须显示--。 */
    uint32_t frequency_millihz;
    uint16_t minimum_mv, maximum_mv, vpp_mv;
    uint8_t enabled, frequency_valid;
} ScopeAnalogMeasure;

typedef struct
{
    /* 脉宽单位纳秒，仅用于保留多段平均的小数；实际分辨率仍为采样间隔。 */
    uint32_t frequency_millihz, high_ns, low_ns;
    uint8_t enabled, frequency_valid, high_valid, low_valid;
} ScopeDigitalMeasure;

typedef struct
{
    ScopeAnalogMeasure analog[2];
    ScopeDigitalMeasure digital[3];
} ScopeMeasurements;

/* 结果每次完整清零，关闭、直流、噪声及不足完整周期均不会继承旧读数。 */
void Scope_Measure(const ScopeFrame *frame, ScopeMeasurements *result);
#endif
