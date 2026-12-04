#ifndef MV_H
#define MV_H

#include "fat32.h"

void move_file_or_directory(FILE *image_file, const Fat32BootSector *boot_sector,
                            uint32_t current_directory_cluster, const char *source,
                            const char *destination);

#endif // MV_H