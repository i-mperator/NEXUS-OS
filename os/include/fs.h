#pragma once
#include "base.h"

enum {FILE_COUNT=32,FILE_NAME=24,FILE_SIZE=8192,DISK_SECTORS=2048};
typedef struct {
    char name[FILE_NAME];
    uint32_t size,sum,revision,bank;
} File;
typedef enum {FS_RAM,FS_DISK,FS_READONLY} Mount;
void fs_init(void);
Mount fs_mode(void);
const File *fs_info(unsigned idx);
uint32_t fs_revision(void);
bool fs_name_valid(const char *name);
int fs_find(const char *name);
const uint8_t *fs_data(unsigned idx);
const char *fs_write(const char *name,const void *src,size_t size);
const char *fs_remove(const char *name);
const char *fs_rename(const char *old,const char *name);
const char *fs_undo(void);
bool fs_command(const char *cmd,const char *args);

bool ata_probe(void);
bool ata_read(unsigned lba,void *buf,unsigned sectors);
bool ata_write(unsigned lba,const void *buf,unsigned sectors);
bool boot_read(unsigned lba,void *buf,unsigned count);

enum { SNAP_COUNT=4, SNAP_BYTES=128000 };
typedef struct {
    char name[FILE_NAME];
    uint32_t revision,files,bytes;
    bool broken;
} Snapshot;
const Snapshot *fs_snapshot(unsigned slot);
const char *fs_capture(unsigned slot,const char *label);
const char *fs_restore(unsigned slot);
const char *fs_forget(unsigned slot);
unsigned fs_snapshot_changes(void);
