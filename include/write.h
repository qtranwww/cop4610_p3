#ifndef WRITE_H
#define WRITE_H

#include "fat32.h"
#include "open_file.h"

void write_file(FILE *image_file, const Fat32BootSector *boot_sector,
                uint32_t current_directory_cluster, const char *filename,
                const char *string);

#endif // WRITE_H