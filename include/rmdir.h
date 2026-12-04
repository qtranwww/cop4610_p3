#ifndef RDIR_H
#define RDIR_H

#include "fat32.h"

void remove_directory(FILE *image_file, const Fat32BootSector *boot_sector,
                      uint32_t current_directory_cluster, const char *dirname);

#endif // RDIR_H