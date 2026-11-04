/* FAT16卷布局固定且通过独立解析测试；USB只读，应用是唯一文件写入者。 */
#include "scope_storage.h"
#include <stdio.h>
#include <string.h>
#define ROOT_SECTOR 65u
#define DATA_SECTOR 69u
#define CSV_CLUSTER 3u
#define BMP_CLUSTER 11u
#define BMP_SIZE (54u + SCOPE_SCREEN_WIDTH * SCOPE_SCREEN_HEIGHT * 3u)
static const char instructions[] =
    "STM32 remote acquisition snapshot\r\n"
    "SAVE creates the latest matching Sxxxxxxx.CSV and Sxxxxxxx.BMP pair.\r\n"
    "CSV voltage=mV, time=us. Empty columns are disabled channels.\r\n"
    "BMP is the actual 480x272 screen of the same frozen frame.\r\n"
    "Each frame contains 50 samples; different frames are not continuous.\r\n"
    "This is a read-only RAM disk. Copy files before saving again or powering off.\r\n"
    "SAVE briefly disconnects/reconnects USB to invalidate PC file caches.\r\n"
    "Connect a data Micro-USB cable to USB FS CN13, not ST-LINK.\r\n";

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t *cluster(ScopeStorage *s, unsigned c)
{
    return s->disk + (DATA_SECTOR + c - 2u) * 512u;
}

/* 两份FAT保持一致；文件使用连续簇但仍填写标准结束标记。 */
static void chain(ScopeStorage *s, unsigned first, unsigned bytes)
{
    unsigned n = (bytes + 511u) / 512u, i;
    for (i = 0; i < n; i++)
    {
        uint16_t next = (uint16_t)(i + 1 < n ? first + i + 1 : 0xffffu);
        put16(s->disk + 512u + (first + i) * 2u, next);
        put16(s->disk + 33u * 512u + (first + i) * 2u, next);
    }
}

static void entry(ScopeStorage *s, unsigned index, const char *name, unsigned first, unsigned bytes)
{
    uint8_t *p = s->disk + ROOT_SECTOR * 512u + index * 32u;
    memcpy(p, name, 11);
    p[11] = 0x21;
    put16(p + 24, 0x21);
    put16(p + 26, (uint16_t)first);
    put32(p + 28, bytes);
    chain(s, first, bytes);
}

static void format(ScopeStorage *s)
{
    uint8_t *p = s->disk;
    memset(p, 0, SCOPE_DISK_BYTES);
    p[0] = 0xeb;
    p[1] = 0x3c;
    p[2] = 0x90;
    memcpy(p + 3, "STM32DAQ", 8);
    put16(p + 11, 512);
    p[13] = 1;
    put16(p + 14, 1);
    p[16] = 2;
    put16(p + 17, 64);
    put16(p + 19, SCOPE_DISK_SECTORS);
    p[21] = 0xf8;
    put16(p + 22, 32);
    put16(p + 24, 32);
    put16(p + 26, 64);
    p[36] = 0x80;
    p[38] = 0x29;
    put32(p + 39, 0x74600001u);
    memcpy(p + 43, "STM32_SCOPE", 11);
    memcpy(p + 54, "FAT16   ", 8);
    p[510] = 0x55;
    p[511] = 0xaa;
    put16(p + 512, 0xfff8);
    put16(p + 514, 0xffff);
    memcpy(p + 33u * 512u, p + 512, 4);
    entry(s, 0, "README  TXT", 2, sizeof(instructions) - 1);
    memcpy(cluster(s, 2), instructions, sizeof(instructions) - 1);
}

void Scope_StorageInit(ScopeStorage *s, uint8_t *disk)
{
    memset(s, 0, sizeof(*s));
    s->disk = disk;
    format(s);
    s->valid = 1;
}

int Scope_StorageBegin(ScopeStorage *s, const ScopeFrame *f, const uint16_t *pixels, uint32_t id,
                       uint32_t uptime)
{
    char name[16], line[160];
    unsigned used, i, ch;
    uint8_t *csv, *bmp;
    if (!s || !s->disk || !f || !pixels || s->busy || !f->period_us || id > 9999999u)
        return 0;
    /* 调用方必须先停止USB，待物理断开至少250ms才允许更新目录及数据。 */
    s->valid = 0;
    s->busy = 1;
    s->pixels = pixels;
    s->capture_id = id;
    s->row = 0;
    format(s);
    put32(s->disk + 39, 0x74600000u + id);
    csv = cluster(s, CSV_CLUSTER);
    used = (unsigned)snprintf(
        (char *)csv, 4096,
        "# capture_id=%lu,uptime_ms=%lu,timebase_us=%u,sample_period_us=%u,mask=%u,points=50\r\n# Voltage=mV; time=us; empty=disabled; one independent snapshot\r\ntime_us,CH1_mV,CH2_mV,D1,D2,D3\r\n",
        (unsigned long)id, (unsigned long)uptime, f->config.timebase_us, f->period_us,
        f->config.mask);
    for (i = 0; i < SCOPE_POINTS; i++)
    {
        unsigned n = (unsigned)snprintf(line, sizeof(line), "%u", i * f->period_us);
        for (ch = 0; ch < 5; ch++)
        {
            line[n++] = ',';
            if (f->config.mask & (1u << ch))
                n += (unsigned)snprintf(line + n, sizeof(line) - n, "%u",
                                        ch < 2 ? f->analog[ch][i]
                                               : (f->digital[i] >> (ch - 2)) & 1u);
        }
        line[n++] = '\r';
        line[n++] = '\n';
        memcpy(csv + used, line, n);
        used += n;
    }
    snprintf(name, sizeof(name), "S%07luCSV", (unsigned long)id);
    entry(s, 1, name, CSV_CLUSTER, used);
    snprintf(name, sizeof(name), "S%07luBMP", (unsigned long)id);
    entry(s, 2, name, BMP_CLUSTER, BMP_SIZE);
    bmp = cluster(s, BMP_CLUSTER);
    bmp[0] = 'B';
    bmp[1] = 'M';
    put32(bmp + 2, BMP_SIZE);
    put32(bmp + 10, 54);
    put32(bmp + 14, 40);
    put32(bmp + 18, SCOPE_SCREEN_WIDTH);
    put32(bmp + 22, SCOPE_SCREEN_HEIGHT);
    put16(bmp + 26, 1);
    put16(bmp + 28, 24);
    put32(bmp + 34, BMP_SIZE - 54u);
    return 1;
}

void Scope_StorageStep(ScopeStorage *s)
{
    unsigned end, x;
    if (!s->busy)
        return;
    end = s->row + 4;
    if (end > SCOPE_SCREEN_HEIGHT)
        end = SCOPE_SCREEN_HEIGHT;
    /* BMP正高度要求自底向上存储，颜色输出B/G/R，源显存是RGB565。 */
    for (; s->row < end; s->row++)
    {
        uint8_t *dest = cluster(s, BMP_CLUSTER) + 54 + s->row * SCOPE_SCREEN_WIDTH * 3;
        const uint16_t *src = s->pixels + (SCOPE_SCREEN_HEIGHT - 1u - s->row) * SCOPE_SCREEN_WIDTH;
        for (x = 0; x < SCOPE_SCREEN_WIDTH; x++)
        {
            unsigned p = src[x], r = (p >> 11) & 31u, g = (p >> 5) & 63u, b = p & 31u;
            dest[x * 3] = (uint8_t)((b << 3) | (b >> 2));
            dest[x * 3 + 1] = (uint8_t)((g << 2) | (g >> 4));
            dest[x * 3 + 2] = (uint8_t)((r << 3) | (r >> 2));
        }
    }
    if (s->row == SCOPE_SCREEN_HEIGHT)
    {
        s->busy = 0;
        s->valid = 1;
    }
}

int Scope_StorageRead(const ScopeStorage *s, uint32_t sector, uint32_t count, uint8_t *dest)
{
    if (!s || !s->disk || !s->valid || s->busy || !dest || !count || sector >= SCOPE_DISK_SECTORS ||
        count > SCOPE_DISK_SECTORS - sector)
        return 0;
    memcpy(dest, s->disk + sector * 512u, count * 512u);
    return 1;
}

/* RAM卷由本模块保证文件连续，先检查簇和长度，避免把目录数据当作文件。 */
int Scope_StorageFile(const ScopeStorage *s, unsigned kind, const uint8_t **data, uint32_t *size)
{
    const uint8_t *p;
    uint32_t cluster_id, offset, n;
    if (!s || !s->valid || s->busy || !s->capture_id || kind > 1 || !data || !size)
        return 0;
    p = s->disk + ROOT_SECTOR * 512u + (kind + 1u) * 32u;
    cluster_id = p[26] | ((uint32_t)p[27] << 8);
    n = p[28] | ((uint32_t)p[29] << 8) | ((uint32_t)p[30] << 16) | ((uint32_t)p[31] << 24);
    if (cluster_id < 2)
        return 0;
    offset = (DATA_SECTOR + cluster_id - 2u) * 512u;
    if (offset >= SCOPE_DISK_BYTES || n > SCOPE_DISK_BYTES - offset)
        return 0;
    *data = s->disk + offset;
    *size = n;
    return 1;
}
