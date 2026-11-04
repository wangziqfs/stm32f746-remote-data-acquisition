/* 直接解析实际生成的FAT16卷，检查文件与截图内容，兼测扇区边界。 */
#include "scope_storage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t disk[SCOPE_DISK_BYTES];
static uint16_t pixels[480 * 272];

static unsigned u16(const uint8_t *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static unsigned u32(const uint8_t *p)
{
    return u16(p) | (u16(p + 2) << 16);
}

static uint8_t *find(const char *name, unsigned *size)
{
    unsigned i;
    uint8_t *root = disk + 65 * 512;
    for (i = 0; i < 64; i++)
        if (!memcmp(root + i * 32, name, 11))
        {
            *size = u32(root + i * 32 + 28);
            return disk + (69 + u16(root + i * 32 + 26) - 2) * 512;
        }
    return NULL;
}

int main(void)
{
    ScopeStorage s;
    ScopeFrame f;
    unsigned i, size;
    uint8_t *csv, *bmp, sector[512];
    FILE *out;
    memset(&f, 0, sizeof(f));
    f.config.timebase_us = 1000;
    f.config.mask = 21;
    f.period_us = 20;
    for (i = 0; i < 50; i++)
    {
        f.analog[0][i] = (uint16_t)(1000 + i);
        f.analog[1][i] = 2999;
        f.digital[i] = (uint8_t)((i % 10 < 5) ? 0 : 7);
    }
    for (i = 0; i < 480 * 272; i++)
        pixels[i] = 0x001f;
    pixels[0] = 0xf800;
    pixels[480 * 271] = 0x07e0;
    Scope_StorageInit(&s, disk);
    assert(!memcmp(disk + 54, "FAT16   ", 8) && disk[510] == 0x55 && disk[511] == 0xaa);
    assert(Scope_StorageBegin(&s, &f, pixels, 42, 1234));
    assert(!Scope_StorageBegin(&s, &f, pixels, 43, 1234));
    assert(!Scope_StorageRead(&s, 0, 1, sector));
    for (i = 0; i < 300 && s.busy; i++)
        Scope_StorageStep(&s);
    assert(!s.busy && s.valid && s.capture_id == 42);
    csv = find("S0000042CSV", &size);
    assert(csv && size > 800);
    assert(strstr((char *)csv, "time_us,CH1_mV,CH2_mV,D1,D2,D3\r\n"));
    assert(strstr((char *)csv, "0,1000,,0,,0\r\n") && strstr((char *)csv, "980,1049,,1,,1\r\n"));
    assert(strstr((char *)csv, "capture_id=42") && strstr((char *)csv, "sample_period_us=20"));
    bmp = find("S0000042BMP", &size);
    assert(bmp && size == 391734 && bmp[0] == 'B' && bmp[1] == 'M');
    assert(u32(bmp + 18) == 480 && u32(bmp + 22) == 272 && u16(bmp + 28) == 24);
    assert(bmp[54] == 0 && bmp[55] == 255 && bmp[56] == 0);
    assert(bmp[54 + 271 * 1440] == 0 && bmp[55 + 271 * 1440] == 0 && bmp[56 + 271 * 1440] == 255);
    assert(Scope_StorageRead(&s, 0, 1, sector) && !memcmp(sector, disk, 512));
    assert(!Scope_StorageRead(&s, SCOPE_DISK_SECTORS, 1, sector));
    assert(!Scope_StorageRead(&s, 0, 0xffffffffu, sector));
    assert(!Scope_StorageRead(&s, 0xffffffffu, 2, sector));
    /* 输出整盘用于独立文件系统工具与图片解码器交叉验证。 */
    out = fopen("storage-test.img", "wb");
    assert(out);
    assert(fwrite(disk, 1, sizeof(disk), out) == sizeof(disk));
    fclose(out);
    assert(Scope_StorageBegin(&s, &f, pixels, 43, 1250));
    while (s.busy)
        Scope_StorageStep(&s);
    assert(!find("S0000042CSV", &size) && find("S0000043CSV", &size));
    puts(
        "PASS storage: FAT16, snapshot CSV, disabled columns, 24-bit BMP colors/row order, atomic readiness and sector bounds");
    return 0;
}
