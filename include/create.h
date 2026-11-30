#pragma once

#include "fat32.h"
#include <stdint.h>
#include <stdio.h>

void make_directory(FILE *image, const Fat32BootSector *boot_sector,
                    uint32_t parent_cluster, const char *name);
void create_file(FILE *image, const Fat32BootSector *boot_sector,
                 uint32_t parent_cluster, const char *name);
