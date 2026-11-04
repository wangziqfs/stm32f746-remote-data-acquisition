/* 显示端纯业务数据类型及接口；阅读顺序：配置→帧→解析器→模型→函数。 */
#ifndef SCOPE_CORE_H
#define SCOPE_CORE_H
#include <stddef.h>
#include <stdint.h>
/* 每帧固定50点，属于协议约束，发送端和显示端必须一致。 */
#define SCOPE_POINTS 50u
/* 8字节帧头，不含CRC、序号和频率回读。 */
#define SCOPE_HEADER 8u
/* 全开时8+100+100+50=258字节；只用于组帧，和DMA接收缓冲大小不同。 */
#define SCOPE_PACKET_MAX 258u
/* 半帧超时100ms；链路和设置等待超时分别为1000ms。 */
#define SCOPE_STREAM_TIMEOUT_MS 100u
#define SCOPE_LINK_TIMEOUT_MS 1000u
#define SCOPE_COMMAND_TIMEOUT_MS 1000u
#define SCOPE_ACTION_TIME 6
#define SCOPE_ACTION_PWM 7

/* timebase_us is both one division and one 50-point snapshot duration. */
/* 配置：timebase_us既是一格时长也是本帧窗口时长；mask低5位是五路开关。 */
typedef struct
{
    uint16_t timebase_us;
    uint8_t mask;
} ScopeConfig;

typedef struct
{
    /* 这一帧携带的实际配置，不能用尚未生效的desired替换它。 */
    ScopeConfig config;
    /* 本帧相邻采样点的微秒间隔；由timebase_us/50得到。 */
    uint16_t period_us;
    /* 两路毫伏数组，发送板已换算；显示端只做坐标映射，不重复乘3300/4095。 */
    uint16_t analog[2][SCOPE_POINTS]; /* millivolts already converted by the peer */
    /* 每点一个数字组合字节，bit0/1/2分别对应D1/D2/D3。 */
    uint8_t digital[SCOPE_POINTS];
} ScopeFrame;

/* 完整合法帧回调：参数为上下文、帧起始地址、完整长度；指针只在回调期间有效。 */
typedef void (*ScopePacketFn)(void *, const uint8_t *, size_t);

typedef struct
{
    /* 流式组帧缓冲和当前占用数；允许分段、粘包、垃圾前缀。 */
    uint8_t bytes[SCOPE_PACKET_MAX];
    size_t used;
    /* good/bad统计解析结果，last_byte_ms处理半帧超时；callback/context连接应用模型。 */
    uint32_t good, bad, last_byte_ms;
    ScopePacketFn callback;
    void *context;
} ScopeParser;

typedef struct
{
    /* desired是用户期望，frame是发送板实际返回的数据；二者在设置等待期间可以不同。 */
    ScopeConfig desired;
    ScopeFrame frame;
    /* pending等待反馈；have_frame有帧；known配置可信；queued待发；command单字节；command_sent已发；uncertain超时/失败待确认。 */
    uint8_t pending, have_frame, known, queued, command, command_sent, uncertain;
    /* PWM通知0无/1发送成功/2发送失败；没有任何字段表示频率已经确认。 */
    uint8_t pwm_notice; /* 0 none, 1 I sent (not frequency confirmed), 2 transmit failed */
    /* 模型接收/拒绝帧计数以及最近有效数据/命令时间；时钟单位ms。 */
    uint32_t received, rejected, last_data_ms, command_ms;
} ScopeModel;

/* 合法时间格仅10000/5000/1000微秒；每格50点，得到200/100/20微秒采样间隔，非法值返回0。 */
uint16_t Scope_Period(uint16_t timebase_us);
/* 检查配置非空、时基合法且mask只用低5位；各位按CH1、CH2、D1、D2、D3排列。 */
int Scope_ConfigValid(const ScopeConfig *cfg);
/* 初始化流式解析器并登记完整帧回调和上下文；不在此处配置串口。 */
void Scope_ParserInit(ScopeParser *p, ScopePacketFn callback, void *context);
/* 流式组帧：允许逐字节、分段和粘包；持续找头、验头、等载荷、验整帧，成功后回调并继续处理剩余帧。 */
void Scope_ParserFeed(ScopeParser *p, const uint8_t *bytes, size_t n);
/* 带时间入口：先处理上一段超时，再喂入新字节并记录时间；任务应使用此接口。 */
void Scope_ParserFeedAt(ScopeParser *p, const uint8_t *bytes, size_t n, uint32_t now);
/* 半帧超过100ms没有新字节则计坏帧并复位，避免残帧长期占用缓冲；无符号时间差支持tick回绕。 */
int Scope_ParserExpire(ScopeParser *p, uint32_t now);
/* 丢弃尚未组完的字节，但保留统计和回调；用于超时切换和接收恢复。 */
void Scope_ParserReset(ScopeParser *p);
/* 协议帧转结构体：先清零关闭通道，再按CH1整段、CH2整段、数字组整段解码；关闭通道不占载荷。 */
int Scope_DecodeData(const uint8_t *p, size_t n, ScopeFrame *frame);
/* 模型初始化：desired全开/10ms仅是本地初值，不会开机盲发A～E；首次合法帧才确定发送板实际状态。 */
void Scope_ModelInit(ScopeModel *m);
/* 接收一帧真实配置和波形；A～H等待返回mask及时间格匹配，I没有频率字段不走此确认。 */
int Scope_Accept(ScopeModel *m, const uint8_t *p, size_t n, uint32_t now);
/* 实时链路条件：已有帧、最近有效帧年龄不超过1000ms；通道全关仍可在线。 */
int Scope_IsLive(const ScopeModel *m, uint32_t now);
/* 模型超时维护：设置等待1秒后不重发切换事件；链路过期时标记配置未知，恢复后以新帧同步。 */
int Scope_ModelTick(ScopeModel *m, uint32_t now);
/* 将触摸动作转为期望配置和待发单字节；在线且空闲才接受真实控制，仅处理真实配置。 */
int Scope_Action(ScopeModel *m, int action, uint32_t now);
/* 只读取待发命令，不改变模型；应用发送后必须调用Scope_CommandSent，否则queued仍有效。 */
int Scope_NextCommand(const ScopeModel *m, uint8_t *command);
/* 消费一次发送事件：A～H等待实际帧配置，I立即结束等待并显示I SENT/I FAIL；I SENT不是频率ACK，失败也不自动重试。 */
void Scope_CommandSent(ScopeModel *m, int success, uint32_t now);
/* 电压转像素：0mV在底部、3000mV在顶部，超3V截顶；加1500做整除舍入，不再把毫伏重复当ADC原码换算。 */
int Scope_AnalogY(uint16_t millivolts, int top, int height);
/* 索引转横坐标：整幅是一个时间格，i/50映射位置；第49号点在98%，不伪造边界上的第51个采样点。 */
int Scope_SampleX(unsigned index, int left, int width);
/* 下拉框按目标时基直接排一个F/G/H，不模拟连续点击；Vpp仅为本帧50点范围。 */
int Scope_SelectTime(ScopeModel *m, uint16_t timebase_us, uint32_t now);
uint16_t Scope_PeakToPeak(const uint16_t *samples);
#endif
