/* 测试说明：协议/模型回归，覆盖96种配置、流式重同步、设置反馈及I命令不假装频率ACK。 */
#include "scope_core.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
static uint8_t wire[258], next[258];
static ScopeFrame decoded;
static unsigned callbacks;

/* 解析成功回调；再次解码并累加次数，检查流式解析器是否重放或漏报帧。 */
static void packet(void *ctx, const uint8_t *p, size_t n)
{
    (void)ctx;
    assert(Scope_DecodeData(p, n, &decoded));
    callbacks++;
}

/* 生成独立合法测试帧；按mask裁剪通道块，含边界毫伏值与数字位组合。 */
static size_t fixture(uint8_t *p, unsigned mask, unsigned code)
{
    unsigned i;
    size_t pos = 8;
    memset(p, 0, 258);
    p[0] = 0xAA;
    p[1] = 0x55;
    p[2] = 1;
    p[3] = (uint8_t)mask;
    p[4] = (uint8_t)code;
    p[5] = 50;
    if (mask & 1)
        for (i = 0; i < 50; i++)
        {
            unsigned v = i == 0 ? 1500 : (i == 49 ? 3300 : i * 60);
            p[pos++] = (uint8_t)v;
            p[pos++] = (uint8_t)(v >> 8);
        }
    if (mask & 2)
        for (i = 0; i < 50; i++)
        {
            unsigned v = 700 + i;
            p[pos++] = (uint8_t)v;
            p[pos++] = (uint8_t)(v >> 8);
        }
    if (mask & 28)
        for (i = 0; i < 50; i++)
            p[pos++] = (uint8_t)((i % 8) & ((mask >> 2) & 7));
    p[6] = (uint8_t)(pos - 8);
    p[7] = (uint8_t)((pos - 8) >> 8);
    return pos;
}

/* 主机测试入口；以下断言必须执行真实被测业务代码，硬件输入由本文件可控桩提供。 */
int main(void)
{
    unsigned mask, code, i;
    size_t n;
    ScopeParser parser;
    FILE *fp;
    n = fixture(wire, 31, 0);
    if (!Scope_DecodeData(wire, n, &decoded))
    {
        puts("FAIL: must decode partner AA55 8-byte header and 50 millivolt samples");
        return 1;
    }
    assert(SCOPE_POINTS == 50 && SCOPE_HEADER == 8 && SCOPE_PACKET_MAX == 258);
    /* 穷举32种mask×3个时基，包含仅CH2、仅数字和全关，验证动态偏移。 */
    for (mask = 0; mask < 32; mask++)
        for (code = 0; code < 3; code++)
        {
            n = fixture(wire, mask, code);
            assert(Scope_DecodeData(wire, n, &decoded));
            assert(decoded.config.mask == mask &&
                   decoded.config.timebase_us == (code == 0 ? 10000 : (code == 1 ? 5000 : 1000)));
            assert(decoded.period_us == (code == 0 ? 200 : (code == 1 ? 100 : 20)));
            assert(decoded.analog[0][0] == ((mask & 1) ? 1500 : 0));
            assert(decoded.analog[1][0] == ((mask & 2) ? 700 : 0));
            assert(decoded.digital[7] == ((mask >> 2) & 7));
        }
    n = fixture(wire, 31, 2);
    fp = fopen("data-vector.bin", "wb");
    assert(fp);
    assert(fwrite(wire, 1, n, fp) == n);
    fclose(fp);
    Scope_ParserInit(&parser, packet, 0);
    /* 垃圾前缀、逐字节输入和后续粘包，检验同步搜索与多帧处理。 */
    Scope_ParserFeed(&parser, (const uint8_t *)"junk\xAA", 5);
    for (i = 0; i < n; i++)
        Scope_ParserFeed(&parser, wire + i, 1);
    assert(callbacks == 1);
    Scope_ParserFeed(&parser, wire, n);
    Scope_ParserFeed(&parser, wire, n);
    assert(callbacks == 3);
    memcpy(next, wire, n);
    next[6] = 255;
    next[7] = 255;
    Scope_ParserFeed(&parser, next, 8);
    Scope_ParserFeed(&parser, wire, n);
    assert(callbacks == 4 && parser.bad > 0);
    {
        ScopeFrame saved = decoded;
        memcpy(next, wire, n);
        next[8] = 0xFF;
        next[9] = 0xFF;
        assert(!Scope_DecodeData(next, n, &decoded));
        assert(memcmp(&saved, &decoded, sizeof(saved)) == 0);
    }
    memcpy(next, wire, n);
    next[208] = 0x80;
    assert(!Scope_DecodeData(next, n, &decoded));
    memcpy(next, wire, n);
    next[4] = 3;
    assert(!Scope_DecodeData(next, n, &decoded));
    memcpy(next, wire, n);
    next[5] = 49;
    assert(!Scope_DecodeData(next, n, &decoded));
    memcpy(next, wire, n);
    next[3] = 0x80;
    assert(!Scope_DecodeData(next, n, &decoded));
    assert(Scope_AnalogY(0, 30, 139) == 168 && Scope_AnalogY(1500, 30, 139) == 99);
    assert(Scope_AnalogY(3000, 30, 139) == 30 && Scope_AnalogY(3300, 30, 139) == 30);
    assert(Scope_SampleX(0, 30, 351) == 30 && Scope_SampleX(49, 30, 351) == 373);
    /* A truncated frame must expire and a following complete frame must recover. */
    Scope_ParserInit(&parser, packet, 0);
    callbacks = 0;
    n = fixture(wire, 31, 2);
    Scope_ParserFeedAt(&parser, wire, 17, 100);
    assert(!Scope_ParserExpire(&parser, 199));
    assert(Scope_ParserExpire(&parser, 200));
    Scope_ParserFeedAt(&parser, wire, n, 201);
    assert(callbacks == 1);
    /* A continuous stream of short frames must not keep a truncated long frame alive. */
    Scope_ParserInit(&parser, packet, 0);
    callbacks = 0;
    n = fixture(wire, 31, 2);
    Scope_ParserFeedAt(&parser, wire, 17, 100);
    n = fixture(next, 0, 0);
    Scope_ParserFeedAt(&parser, next, n, 140);
    if (callbacks != 1)
    {
        puts("FAIL: truncated long frame must recover immediately on subsequent short AA55 frame");
        return 1;
    }
    for (i = 0; i < 40; i++)
        Scope_ParserFeedAt(&parser, next, n, 180 + 40 * i);
    assert(callbacks == 41 && parser.used == 0);
    /* Timestamp subtraction must survive tick wrap. */
    Scope_ParserFeedAt(&parser, wire, 9, 0xFFFFFFE0u);
    assert(Scope_ParserExpire(&parser, 100));
    /* 配置控制状态机：禁止未知状态盲切、禁止等待期间重入、旧mask不算确认、超时不重发。 */
    {
        ScopeModel m;
        uint8_t cmd = 0;
        Scope_ModelInit(&m);
        assert(!m.pending && !m.known && !Scope_NextCommand(&m, &cmd));
        assert(!Scope_Action(&m, 1, 50)); /* Never blindly toggle before an actual mask. */
        n = fixture(wire, 3, 0);
        assert(Scope_Accept(&m, wire, n, 100));
        assert(m.desired.mask == 3 && m.known);
        assert(Scope_Action(&m, 1, 101));
        assert(m.desired.mask == 2 && Scope_NextCommand(&m, &cmd) && cmd == 'A');
        assert(!Scope_Action(&m, 2, 102));
        Scope_CommandSent(&m, 1, 102);
        assert(!Scope_NextCommand(&m, &cmd));
        Scope_ModelTick(&m, 500);
        assert(m.pending && !Scope_NextCommand(&m, &cmd));
        assert(Scope_Accept(&m, wire, n, 600) &&
               m.pending); /* Old mask is still actual, not confirmation. */
        n = fixture(wire, 2, 0);
        assert(Scope_Accept(&m, wire, n, 601) && !m.pending && m.frame.config.mask == 2);
        assert(Scope_Action(&m, 6, 602));
        assert(Scope_NextCommand(&m, &cmd) && cmd == 'G');
        Scope_CommandSent(&m, 1, 603);
        n = fixture(wire, 2, 1);
        assert(Scope_Accept(&m, wire, n, 604) && !m.pending && m.frame.period_us == 100);
        assert(Scope_Action(&m, 6, 605));
        assert(Scope_NextCommand(&m, &cmd) && cmd == 'H');
        Scope_CommandSent(&m, 1, 606);
        n = fixture(wire, 2, 2);
        assert(Scope_Accept(&m, wire, n, 607));
        assert(Scope_Action(&m, 6, 608));
        assert(Scope_NextCommand(&m, &cmd) && cmd == 'F');
        Scope_CommandSent(&m, 1, 609);
        assert(Scope_ModelTick(&m, 1609) && !m.pending && m.uncertain &&
               !Scope_NextCommand(&m, &cmd));
        n = fixture(wire, 0, 0);
        assert(Scope_Accept(&m, wire, n, 1610) && m.known && !m.uncertain && m.desired.mask == 0);
        for (i = 1; i <= 5; i++)
        {
            assert(Scope_Action(&m, (int)i, 1614 + 3 * i));
            assert(Scope_NextCommand(&m, &cmd) && cmd == 'A' + i - 1);
            Scope_CommandSent(&m, 1, 1614 + 3 * i);
            n = fixture(wire, 1u << (i - 1), 0);
            assert(Scope_Accept(&m, wire, n, 1615 + 3 * i) && !m.pending);
            n = fixture(wire, 0, 0);
            assert(Scope_Accept(&m, wire, n, 1616 + 3 * i));
        }
        /* 验收版旧动作8无效；在线状态不会切入模拟数据。 */
        assert(!Scope_Action(&m, 8, 1640));
        m.known = 0;
        m.have_frame = 0;
        assert(!Scope_Action(&m, 1, 1643));
        n = fixture(wire, 31, 0);
        Scope_Accept(&m, wire, n, 1700);
        assert(Scope_Action(&m, 1, 1701));
        Scope_CommandSent(&m, 0, 1702);
        assert(!m.pending && !m.known && m.uncertain);
        Scope_Accept(&m, wire, n, 1800);
        assert(Scope_ModelTick(&m, 2801) && !m.known && !Scope_IsLive(&m, 2801));
        assert(!Scope_Action(&m, 1, 2801));
    }
    /* I事件专项：在线只入队一次、没有频率ACK、发送失败和DEMO/离线不能再发。 */
    {
        ScopeModel m;
        uint8_t cmd = 0;
        ScopeConfig saved;
        Scope_ModelInit(&m);
        assert(!Scope_Action(&m, 7, 10));
        n = fixture(wire, 3, 0);
        assert(Scope_Accept(&m, wire, n, 100));
        saved = m.desired;
        if (!Scope_Action(&m, 7, 101))
        {
            puts("FAIL: live PWM NEXT must queue one I command");
            return 1;
        }
        assert(Scope_NextCommand(&m, &cmd) && cmd == 'I');
        assert(!Scope_Action(&m, 7, 102) && !Scope_Action(&m, 1, 102));
        assert(Scope_Accept(&m, wire, n, 103) && m.pending);
        Scope_CommandSent(&m, 1, 104);
        assert(!m.pending && !Scope_NextCommand(&m, &cmd));
        assert(m.desired.mask == saved.mask && m.desired.timebase_us == saved.timebase_us);
        assert(Scope_Action(&m, 7, 105));
        Scope_CommandSent(&m, 0, 106);
        assert(!m.pending && !m.known && !Scope_NextCommand(&m, &cmd));
        assert(!Scope_Action(&m, 7, 107));
        assert(Scope_Accept(&m, wire, n, 110));
        assert(!Scope_Action(&m, 8, 111));
    }
    puts(
        "PASS: partner AA55, 32 masks x 3 scans, streaming and controls including one-shot I without frequency ACK");
    return 0;
}
