/* FatFs持久化状态机；仅在USB已经停止后访问卡，绝不覆盖现有文件。 */
#ifndef SCOPE_ARCHIVE_H
#define SCOPE_ARCHIVE_H
#include "scope_storage.h"
#include "ff.h"

typedef struct
{
    FATFS fs;
    FIL file;
    const ScopeStorage *snapshot;
    /* 根目录其他项目仅统计与摘要，不读取或显示用户文件内容。 */
    uint32_t last_id, offset, other_root_count, other_root_hash;
    FRESULT error;
    uint8_t busy, phase, opened;
    uint8_t verify[4096];
} ScopeArchive;

/* 挂载扫描后卸载，初始化不创建目录、不写入卡；last_id含不完整临时文件编号。 */
int Scope_ArchiveInit(ScopeArchive *archive);
int Scope_ArchiveBegin(ScopeArchive *archive, const ScopeStorage *snapshot);
void Scope_ArchivePoll(ScopeArchive *archive);
#endif
