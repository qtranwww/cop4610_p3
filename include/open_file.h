#pragma once

#include "directory.h"
#include "fat32.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define MAX_OPEN_FILES 10
#define OPEN_FILE_PATH_LENGTH 4352

typedef struct {
    bool in_use;
    char name[FAT32_SHORT_NAME_LENGTH];
    char mode[3];
    char path[OPEN_FILE_PATH_LENGTH];
    uint32_t directory_cluster;
    uint32_t offset;
} OpenFile;

OpenFile *find_open_file(uint32_t directory_cluster, const Fat32DirectoryEntry *entry);
OpenFile *get_open_file(FILE *image, const Fat32BootSector *boot_sector,
                        uint32_t directory_cluster, const char *name,
                        Fat32DirectoryEntry *entry);
void open_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name,
               const char *flags, const char *path);
void close_file(FILE *image, const Fat32BootSector *boot_sector,
                uint32_t directory_cluster, const char *name);
void list_open_files(void);
void seek_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name, const char *offset_text);
void read_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name, const char *size_text);
