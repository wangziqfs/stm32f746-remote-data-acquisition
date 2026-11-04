/* SDRAM中的只读FAT16卷，最新一组CSV/BMP；不需要TF卡，掉电后不保留。 */
#ifndef SCOPE_STORAGE_H
#define SCOPE_STORAGE_H
#include "scope_core.h"
#define SCOPE_DISK_SECTORS 8192u
#define SCOPE_DISK_BYTES (SCOPE_DISK_SECTORS * 512u)
#define SCOPE_SCREEN_WIDTH 480u
#define SCOPE_SCREEN_HEIGHT 272u

typedef struct
{
    uint8_t *disk;
    const uint16_t *pixels;
    uint32_t capture_id;
    unsigned row;
    uint8_t busy, valid;
} ScopeStorage;

/* disk指向独占4MiB内存；初始化后只有README，保存结束才公布CSV与BMP。 */
void Scope_StorageInit(ScopeStorage *storage, uint8_t *disk);
int Scope_StorageBegin(ScopeStorage *storage, const ScopeFrame *frame, const uint16_t *rgb565,
                       uint32_t capture_id, uint32_t uptime_ms);
/* 每次转换四行图片，避免长时间阻塞串口接收和触摸；输入截图在结束前不得改变。 */
void Scope_StorageStep(ScopeStorage *storage);
/* 只读扇区接口，完整检查范围与整数溢出；busy期间不能读取更新中的卷。 */
int Scope_StorageRead(const ScopeStorage *storage, uint32_t sector, uint32_t count,
                      uint8_t *destination);
/* 获取已完成快照的连续CSV(0)/BMP(1)内容，供SD保存；未完成时拒绝访问。 */
int Scope_StorageFile(const ScopeStorage *storage, unsigned kind, const uint8_t **data,
                      uint32_t *size);
#endif
