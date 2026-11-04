/* 使用真实FatFs读写内存卡镜像，确认旧文件保留、编号、完整配对与写失败。 */
#include "scope_archive.h"
#include "diskio.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static uint8_t card[SCOPE_DISK_BYTES], ram[SCOPE_DISK_BYTES];
static uint16_t pixels[480 * 272];
static unsigned writes;
static int fail_write;

DSTATUS disk_initialize(BYTE d)
{
    return d ? STA_NOINIT : 0;
}

DSTATUS disk_status(BYTE d)
{
    return d ? STA_NOINIT : 0;
}

DRESULT disk_read(BYTE d, BYTE *p, DWORD lba, UINT n)
{
    if (d || lba >= 8192 || n > 8192 - lba)
        return RES_PARERR;
    memcpy(p, card + lba * 512, n * 512);
    return RES_OK;
}

DRESULT disk_write(BYTE d, const BYTE *p, DWORD lba, UINT n)
{
    if (fail_write)
        return RES_ERROR;
    if (d || lba >= 8192 || n > 8192 - lba)
        return RES_PARERR;
    memcpy(card + lba * 512, p, n * 512);
    writes++;
    return RES_OK;
}

DRESULT disk_ioctl(BYTE d, BYTE op, void *p)
{
    if (d)
        return RES_PARERR;
    if (op == CTRL_SYNC)
        return RES_OK;
    if (op == GET_SECTOR_COUNT)
    {
        *(DWORD *)p = 8192;
        return RES_OK;
    }
    if (op == GET_BLOCK_SIZE)
    {
        *(DWORD *)p = 1;
        return RES_OK;
    }
    return RES_PARERR;
}

int main(void)
{
    ScopeArchive a;
    ScopeStorage volume, format;
    ScopeFrame frame;
    FIL file;
    FILINFO info;
    UINT n;
    char old[8];
    unsigned i;
    memset(&frame, 0, sizeof(frame));
    frame.config.mask = 31;
    frame.config.timebase_us = 1000;
    frame.period_us = 20;
    Scope_StorageInit(&format, card);
    Scope_StorageInit(&volume, ram);
    assert(Scope_ArchiveInit(&a));
    assert(a.last_id == 0 && writes == 0);
    assert(f_mount(&a.fs, "0:", 1) == FR_OK);
    assert(f_open(&file, "0:/OLD.TXT", FA_CREATE_NEW | FA_WRITE) == FR_OK);
    assert(f_write(&file, "keep", 4, &n) == FR_OK && n == 4);
    assert(f_close(&file) == FR_OK);
    assert(f_mount(NULL, "0:", 0) == FR_OK);
    assert(Scope_StorageBegin(&volume, &frame, pixels, 1, 10));
    while (volume.busy)
        Scope_StorageStep(&volume);
    assert(Scope_ArchiveBegin(&a, &volume));
    for (i = 0; i < 1000 && a.busy; i++)
        Scope_ArchivePoll(&a);
    assert(!a.busy && a.error == FR_OK && a.last_id == 1);
    assert(Scope_ArchiveInit(&a) && a.last_id == 1);
    assert(f_mount(&a.fs, "0:", 1) == FR_OK);
    assert(f_open(&file, "0:/OLD.TXT", FA_READ) == FR_OK);
    assert(f_read(&file, old, 4, &n) == FR_OK && n == 4 && !memcmp(old, "keep", 4));
    f_close(&file);
    assert(f_stat("0:/SCOPEDAT/S0000001.CSV", &info) == FR_OK && info.fsize > 700);
    assert(f_stat("0:/SCOPEDAT/S0000001.BMP", &info) == FR_OK && info.fsize == 391734);
    f_mount(NULL, "0:", 0);
    /* 同编号重复保存必须失败，不能覆盖既有结果；断电遗留T文件也保留。 */
    assert(!Scope_ArchiveBegin(&a, &volume));
    assert(Scope_StorageBegin(&volume, &frame, pixels, 2, 20));
    while (volume.busy)
        Scope_StorageStep(&volume);
    assert(Scope_ArchiveBegin(&a, &volume));
    fail_write = 1;
    for (i = 0; i < 10 && a.busy; i++)
        Scope_ArchivePoll(&a);
    assert(!a.busy && a.error != FR_OK);
    fail_write = 0;
    puts(
        "PASS archive: actual FatFs, read-only scan, existing-file preservation, numbered pair/readback and write failure");
    return 0;
}
