/* 写临时文件、关闭同步、逐字节读回核对、改名发布；断电遗留文件保留供排查。 */
#include "scope_archive.h"
#include <stdio.h>
#include <string.h>

static void path(char *out, uint32_t id, unsigned kind, int temporary)
{
    snprintf(out, 40, "0:/SCOPEDAT/%c%07lu.%s", temporary ? 'T' : 'S', (unsigned long)id,
             kind ? "BMP" : "CSV");
}

static void stop(ScopeArchive *a, FRESULT error)
{
    if (a->opened)
    {
        FRESULT closed = f_close(&a->file);
        if (error == FR_OK)
            error = closed;
        a->opened = 0;
    }
    a->error = error;
    a->busy = 0;
    f_mount(NULL, "0:", 0);
}

int Scope_ArchiveInit(ScopeArchive *a)
{
    DIR dir;
    FILINFO item;
    FRESULT e;
    memset(a, 0, sizeof(*a));
    e = f_mount(&a->fs, "0:", 1);
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    /* 记录SCOPEDAT以外的根目录条目摘要，用于保存前后保护核对。 */
    e = f_opendir(&dir, "0:/");
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    for (;;)
    {
        uint32_t hash = 2166136261u;
        unsigned i;
        e = f_readdir(&dir, &item);
        if (e != FR_OK || !item.fname[0])
            break;
        if (!strcmp(item.fname, "SCOPEDAT"))
            continue;
        for (i = 0; item.fname[i]; i++)
            hash = (hash ^ (uint8_t)item.fname[i]) * 16777619u;
        hash = (hash ^ (uint32_t)item.fsize) * 16777619u;
        a->other_root_hash ^= hash;
        a->other_root_count++;
    }
    f_closedir(&dir);
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    e = f_opendir(&dir, "0:/SCOPEDAT");
    if (e == FR_NO_PATH)
    {
        stop(a, FR_OK);
        return 1;
    }
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    for (;;)
    {
        uint32_t id = 0;
        unsigned i;
        e = f_readdir(&dir, &item);
        if (e != FR_OK || !item.fname[0])
            break;
        /* 只识别本功能的S/T七位编号CSV/BMP，不操作卡内其他文件。 */
        if (strlen(item.fname) != 12 || (item.fname[0] != 'S' && item.fname[0] != 'T') ||
            item.fname[8] != '.' ||
            (strcmp(item.fname + 9, "CSV") && strcmp(item.fname + 9, "BMP")))
            continue;
        for (i = 1; i < 8; i++)
        {
            if (item.fname[i] < '0' || item.fname[i] > '9')
                break;
            id = id * 10u + (unsigned)(item.fname[i] - '0');
        }
        if (i == 8 && id > a->last_id)
            a->last_id = id;
    }
    f_closedir(&dir);
    stop(a, e);
    return e == FR_OK;
}

int Scope_ArchiveBegin(ScopeArchive *a, const ScopeStorage *snapshot)
{
    FRESULT e;
    char name[40];
    if (a->busy || !snapshot || !snapshot->valid || snapshot->busy ||
        snapshot->capture_id <= a->last_id)
        return 0;
    a->snapshot = snapshot;
    a->error = FR_OK;
    a->offset = 0;
    a->phase = 1;
    e = f_mount(&a->fs, "0:", 1);
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    e = f_mkdir("0:/SCOPEDAT");
    if (e != FR_OK && e != FR_EXIST)
    {
        stop(a, e);
        return 0;
    }
    path(name, snapshot->capture_id, 0, 1);
    e = f_open(&a->file, name, FA_WRITE | FA_CREATE_NEW);
    if (e != FR_OK)
    {
        stop(a, e);
        return 0;
    }
    a->opened = 1;
    a->busy = 1;
    return 1;
}

void Scope_ArchivePoll(ScopeArchive *a)
{
    const uint8_t *source;
    uint32_t length, chunk;
    UINT done;
    FRESULT e;
    char name[40];
    unsigned kind;
    if (!a->busy)
        return;
    kind = (a->phase == 1 || a->phase == 3) ? 0u : 1u;
    if (!Scope_StorageFile(a->snapshot, kind, &source, &length))
    {
        stop(a, FR_INT_ERR);
        return;
    }
    chunk = length - a->offset;
    if (chunk > sizeof(a->verify))
        chunk = sizeof(a->verify);
    if (a->phase <= 2)
        e = f_write(&a->file, source + a->offset, chunk, &done);
    else
    {
        e = f_read(&a->file, a->verify, chunk, &done);
        if (e == FR_OK && done == chunk && memcmp(a->verify, source + a->offset, chunk))
            e = FR_INT_ERR;
    }
    if (e != FR_OK || done != chunk)
    {
        stop(a, e == FR_OK ? FR_DISK_ERR : e);
        return;
    }
    a->offset += chunk;
    if (a->offset != length)
        return;
    e = f_close(&a->file);
    a->opened = 0;
    if (e != FR_OK)
    {
        stop(a, e);
        return;
    }
    a->phase++;
    a->offset = 0;
    if (a->phase == 5)
    {
        char final[40];
        /* 两份均核验后改名，CSV最后发布；中断留下的T文件不会覆盖旧快照。 */
        path(name, a->snapshot->capture_id, 1, 1);
        path(final, a->snapshot->capture_id, 1, 0);
        e = f_rename(name, final);
        if (e == FR_OK)
        {
            path(name, a->snapshot->capture_id, 0, 1);
            path(final, a->snapshot->capture_id, 0, 0);
            e = f_rename(name, final);
        }
        if (e == FR_OK)
            a->last_id = a->snapshot->capture_id;
        stop(a, e);
        return;
    }
    kind = a->phase == 3 ? 0u : 1u;
    path(name, a->snapshot->capture_id, kind, 1);
    e = f_open(&a->file, name, a->phase == 2 ? (FA_WRITE | FA_CREATE_NEW) : FA_READ);
    if (e != FR_OK)
    {
        stop(a, e);
        return;
    }
    a->opened = 1;
}
