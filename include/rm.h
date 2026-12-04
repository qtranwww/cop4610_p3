#ifndef RM_H
#define RM_H

#include "fat32.h"

void remove_file(FILE *image_file, const Fat32BootSector *boot_sector,
                 uint32_t current_directory_cluster, const char *filename);

#endif // RM_H