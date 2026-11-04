/* 显示端业务：协议、流式解析、配置模型、坐标换算；不依赖具体HAL。 */
#include "scope_core.h"
#include <string.h>

/* 小端解码：p[0]是低字节，p[1]左移8位后合成uint16_t；不依赖未对齐指针强转。 */
static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

/* 合法时间格仅10000/5000/1000微秒；每格50点，得到200/100/20微秒采样间隔，非法值返回0。 */
uint16_t Scope_Period(uint16_t tb)
{
    return (tb == 10000 || tb == 5000 || tb == 1000) ? (uint16_t)(tb / 50u) : 0;
}

/* 检查配置非空、时基合法且mask只用低5位；各位按CH1、CH2、D1、D2、D3排列。 */
int Scope_ConfigValid(const ScopeConfig *c)
{
    return c && Scope_Period(c->timebase_us) && !(c->mask & 0xE0u);
}

/* 将协议扫描码0/1/2映射为10/5/1ms；调用前已经由帧头校验保证code<=2。 */
static uint16_t timebase(uint8_t code)
{
    return code == 0 ? 10000 : (code == 1 ? 5000 : 1000);
}

/* 动态载荷公式：每路开启的模拟通道100字节；只要任意数字路开启，共用50字节；全关为0。 */
static size_t payload_size(uint8_t mask)
{
    return ((mask & 1u) ? 100u : 0u) + ((mask & 2u) ? 100u : 0u) + ((mask & 28u) ? 50u : 0u);
}

/* 帧头8字节：AA55、类型01、mask、扫描码、点数50、载荷长度小端；不凭同步头单独认定合法。 */
static int header_valid(const uint8_t *p)
{
    return p[0] == 0xAA && p[1] == 0x55 && p[2] == 1 && !(p[3] & 0xE0u) && p[4] <= 2 &&
           p[5] == 50 && get16(p + 6) == payload_size(p[3]);
}

/* 整帧二次校验：长度必须准确；模拟毫伏不超过3300；数字不得置位未开启的通道。无CRC不能检出所有合法范围内的误码。 */
static int packet_valid(const uint8_t *p, size_t n)
{
    size_t offset = 8;
    unsigned i, ch;
    uint8_t enabled;
    if (!p || n < 8 || !header_valid(p) || n != 8u + get16(p + 6))
        return 0;
    /* 逐路验毫伏；offset只在开启通道前进，因而仅CH2开启时也从第8字节解码。 */
    for (ch = 0; ch < 2; ch++)
        if (p[3] & (1u << ch))
            for (i = 0; i < 50; i++, offset += 2)
                if (get16(p + offset) > 3300)
                    return 0;
    enabled = (uint8_t)((p[3] >> 2) & 7u);
    if (enabled)
        for (i = 0; i < 50; i++, offset++)
            if (p[offset] & (uint8_t)~enabled)
                return 0;
    return 1;
}

/* 协议帧转结构体：先清零关闭通道，再按CH1整段、CH2整段、数字组整段解码；关闭通道不占载荷。 */
int Scope_DecodeData(const uint8_t *p, size_t n, ScopeFrame *f)
{
    size_t offset = 8;
    unsigned i, ch;
    if (!f || !packet_valid(p, n))
        return 0;
    /* 清除上帧残留：关闭的模拟路和未启用数字位不应显示旧数据。 */
    memset(f, 0, sizeof(*f));
    f->config.mask = p[3];
    f->config.timebase_us = timebase(p[4]);
    f->period_us = Scope_Period(f->config.timebase_us);
    for (ch = 0; ch < 2; ch++)
        if (p[3] & (1u << ch))
            for (i = 0; i < 50; i++, offset += 2)
                f->analog[ch][i] = get16(p + offset);
    if (p[3] & 28u)
        for (i = 0; i < 50; i++)
            f->digital[i] = p[offset++];
    return 1;
}

/* 初始化流式解析器并登记完整帧回调和上下文；不在此处配置串口。 */
void Scope_ParserInit(ScopeParser *p, ScopePacketFn fn, void *ctx)
{
    memset(p, 0, sizeof(*p));
    p->callback = fn;
    p->context = ctx;
}

/* 丢弃尚未组完的字节，但保留统计和回调；用于超时切换和接收恢复。 */
void Scope_ParserReset(ScopeParser *p)
{
    p->used = 0;
}

/* 从解析缓冲前端移除n字节，剩余字节前移；n由已接收长度约束，不用于DMA硬件缓冲。 */
static void discard(ScopeParser *p, size_t n)
{
    p->used -= n;
    memmove(p->bytes, p->bytes + n, p->used);
}

/* 流式组帧：允许逐字节、分段和粘包；持续找头、验头、等载荷、验整帧，成功后回调并继续处理剩余帧。 */
void Scope_ParserFeed(ScopeParser *p, const uint8_t *bytes, size_t n)
{
    size_t need, candidate;
    while (n--)
    {
        if (p->used == sizeof(p->bytes))
        {
            discard(p, 1);
            p->bad++;
        }
        p->bytes[p->used++] = *bytes++;
        /* 每读入一个字节都尽可能处理；缓冲里可能还有下一帧，不把一次DMA事件等同于一帧。 */
        for (;;)
        {
            /* 同步搜索只丢掉已经确定不可能成为AA55开头的前缀，保留单个AA等待下一字节。 */
            while (p->used && (p->bytes[0] != 0xAA || (p->used > 1 && p->bytes[1] != 0x55)))
                discard(p, 1);
            if (p->used < 8)
                break;
            if (!header_valid(p->bytes))
            {
                p->bad++;
                discard(p, 1);
                continue;
            }
            need = 8u + get16(p->bytes + 6);
            /* AA55 cannot occur in a valid payload: analog high bytes are <= 0x0C,
      and digital bytes are <= 7. A new marker therefore ends a truncated frame. */
            /* 合法载荷里不可能出现AA55：模拟高字节<=0C、数字字节<=07。因此新帧头可打断未收完的残帧。 */
            for (candidate = 8; candidate + 1 < p->used; candidate++)
                if (p->bytes[candidate] == 0xAA && p->bytes[candidate + 1] == 0x55)
                    break;
            if (candidate + 1 < p->used)
            {
                p->bad++;
                discard(p, candidate);
                continue;
            }
            if (p->used < need)
                break;
            if (!packet_valid(p->bytes, need))
            {
                p->bad++;
                discard(p, 1);
                continue;
            }
            /* 完整合法帧才交给模型；回调在任务上下文执行，不在DMA中断里更新界面。 */
            p->good++;
            if (p->callback)
                p->callback(p->context, p->bytes, need);
            discard(p, need);
        }
    }
}

/* 半帧超过100ms没有新字节则计坏帧并复位，避免残帧长期占用缓冲；无符号时间差支持tick回绕。 */
int Scope_ParserExpire(ScopeParser *p, uint32_t now)
{
    if (p->used && (uint32_t)(now - p->last_byte_ms) >= SCOPE_STREAM_TIMEOUT_MS)
    {
        p->bad++;
        Scope_ParserReset(p);
        return 1;
    }
    return 0;
}

/* 带时间入口：先处理上一段超时，再喂入新字节并记录时间；任务应使用此接口。 */
void Scope_ParserFeedAt(ScopeParser *p, const uint8_t *bytes, size_t n, uint32_t now)
{
    Scope_ParserExpire(p, now);
    if (n)
    {
        Scope_ParserFeed(p, bytes, n);
        p->last_byte_ms = now;
    }
}

/* 模型初始化：desired全开/10ms仅是本地初值，不会开机盲发A～E；首次合法帧才确定发送板实际状态。 */
void Scope_ModelInit(ScopeModel *m)
{
    memset(m, 0, sizeof(*m));
    m->desired.timebase_us = 10000;
    m->desired.mask = 31;
}

/* 接收一帧真实配置和波形；A～H等待返回mask及时间格匹配，I没有频率字段不走此确认。 */
int Scope_Accept(ScopeModel *m, const uint8_t *p, size_t n, uint32_t now)
{
    if (!Scope_DecodeData(p, n, &m->frame))
    {
        m->rejected++;
        return 0;
    }
    /* 只有通过整帧校验才刷新链路时间；噪声和半帧不能维持LIVE。 */
    m->last_data_ms = now;
    m->have_frame = 1;
    m->known = 1;
    m->uncertain = 0;
    m->received++;
    /* 返回值匹配是配置反馈而非协议ACK包；同时比较mask和时基，避免用旧状态提前解除等待。 */
    if (m->pending && m->command_sent && m->frame.config.mask == m->desired.mask &&
        m->frame.config.timebase_us == m->desired.timebase_us)
    {
        m->pending = 0;
        m->command_sent = 0;
    }
    if (!m->pending)
        m->desired = m->frame.config;
    return 1;
}

/* 实时链路条件：已有帧、最近有效帧年龄不超过1000ms；通道全关仍可在线。 */
int Scope_IsLive(const ScopeModel *m, uint32_t now)
{
    return m->have_frame && (uint32_t)(now - m->last_data_ms) <= SCOPE_LINK_TIMEOUT_MS;
}

/* 模型超时维护：设置等待1秒后不重发切换事件；链路过期时标记配置未知，恢复后以新帧同步。 */
int Scope_ModelTick(ScopeModel *m, uint32_t now)
{
    int changed = 0;
    if (m->pending && m->command_sent &&
        (uint32_t)(now - m->command_ms) >= SCOPE_COMMAND_TIMEOUT_MS)
    {
        m->pending = 0;
        m->queued = 0;
        m->uncertain = 1;
        m->desired = m->frame.config;
        changed = 1;
    }
    if (m->known && !Scope_IsLive(m, now))
    {
        m->known = 0;
        m->pending = 0;
        m->queued = 0;
        m->pwm_notice = 0;
        changed = 1;
    }
    return changed;
}

/* 将触摸动作转为期望配置和待发单字节；在线且空闲才接受真实控制，仅处理真实配置。 */
int Scope_Action(ScopeModel *m, int action, uint32_t now)
{
    ScopeConfig c = m->desired;
    uint8_t cmd;
    /* 验收版仅接受真实在线控制，旧动作8已删除；配置等待期间不重入。 */
    if (action < 1 || action > SCOPE_ACTION_PWM)
        return 0;
    if (!m->known || m->pending || !Scope_IsLive(m, now))
        return 0;
    c = m->frame.config;
    /* 动作1～5翻转mask对应位并映射A～E；动作6生成F/G/H；动作7为I，不猜测实际频率。 */
    if (action <= 5)
    {
        c.mask ^= (uint8_t)(1u << (action - 1));
        cmd = (uint8_t)('A' + action - 1);
    }
    else if (action == SCOPE_ACTION_TIME)
    {
        c.timebase_us = c.timebase_us == 10000 ? 5000 : (c.timebase_us == 5000 ? 1000 : 10000);
        cmd = c.timebase_us == 10000 ? 'F' : (c.timebase_us == 5000 ? 'G' : 'H');
    }
    else
        cmd = 'I';
    m->desired = c;
    /* 建立一次待发送事件；pending锁住后续真实操作，queued交由应用任务消费。 */
    m->command = cmd;
    m->queued = 1;
    m->pending = 1;
    m->command_sent = 0;
    m->command_ms = now;
    m->uncertain = 0;
    m->pwm_notice = 0;
    return 1;
}

/* 只读取待发命令，不改变模型；应用发送后必须调用Scope_CommandSent，否则queued仍有效。 */
int Scope_NextCommand(const ScopeModel *m, uint8_t *cmd)
{
    if (!cmd || !m->pending || !m->queued)
        return 0;
    *cmd = m->command;
    return 1;
}

/* 消费一次发送事件：A～H等待实际帧配置，I立即结束等待并显示I SENT/I FAIL；I SENT不是频率ACK，失败也不自动重试。 */
void Scope_CommandSent(ScopeModel *m, int success, uint32_t now)
{
    m->queued = 0;
    m->command_sent = 1;
    m->command_ms = now;
    /* I不改变帧mask/扫描码，不能用相同配置伪造频率确认；只保留“命令已发送”提示。 */
    if (m->command == 'I')
    {
        /* I has no feedback field. A matching mask is not a PWM acknowledgement. */
        m->pending = 0;
        m->command_sent = 0;
        m->pwm_notice = (uint8_t)(success ? 1 : 2);
        m->desired = m->frame.config;
    }
    if (!success)
    {
        m->pending = 0;
        m->known = 0;
        m->uncertain = 1;
    }
}

/* 电压转像素：0mV在底部、3000mV在顶部，超3V截顶；加1500做整除舍入，不再把毫伏重复当ADC原码换算。 */
int Scope_AnalogY(uint16_t mv, int top, int height)
{
    if (mv > 3000)
        mv = 3000;
    return top + height - 1 - (int)(((uint32_t)mv * (uint32_t)(height - 1) + 1500u) / 3000u);
}

/* 索引转横坐标：整幅是一个时间格，i/50映射位置；第49号点在98%，不伪造边界上的第51个采样点。 */
int Scope_SampleX(unsigned i, int left, int width)
{
    if (i >= 50)
        i = 49;
    return left + (int)(i * (unsigned)(width - 1) / 50u);
}

/* 选择目标时基使用幂等的F/G/H字节，禁止离线、设置等待和非法值；选择当前值不发命令。 */
int Scope_SelectTime(ScopeModel *m, uint16_t tb, uint32_t now)
{
    if (!Scope_Period(tb) || !m->known || m->pending || !Scope_IsLive(m, now) ||
        m->frame.config.timebase_us == tb)
        return 0;
    m->desired = m->frame.config;
    m->desired.timebase_us = tb;
    m->command = (uint8_t)(tb == 10000 ? 'F' : (tb == 5000 ? 'G' : 'H'));
    m->queued = 1;
    m->pending = 1;
    m->command_sent = 0;
    m->command_ms = now;
    m->uncertain = 0;
    m->pwm_notice = 0;
    return 1;
}

/* 只描述当前窗口的峰峰值，不等于长期/精密电压测量。 */
uint16_t Scope_PeakToPeak(const uint16_t *p)
{
    uint16_t lo = 3300, hi = 0;
    unsigned i;
    if (!p)
        return 0;
    for (i = 0; i < SCOPE_POINTS; i++)
    {
        if (p[i] < lo)
            lo = p[i];
        if (p[i] > hi)
            hi = p[i];
    }
    return (uint16_t)(hi - lo);
}
