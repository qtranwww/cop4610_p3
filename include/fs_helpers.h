#pragma once

#include "directory.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* Finds an entry and returns its byte offset within the image. */
bool find_directory_entry_offset(FILE *image,
                                 const Fat32BootSector *boot_sector,
                                 uint32_t directory_cluster,
                                 const char *name,
                                 long *entry_offset,
                                 Fat32DirectoryEntry *entry);

/* Marks a directory entry as deleted by setting DIR_Name[0] to 0xE5. */
bool mark_directory_entry_deleted(FILE *image, long entry_offset);

/* Releases every cluster in a FAT chain. Cluster zero is treated as empty. */
bool free_cluster_chain(FILE *image, const Fat32BootSector *boot_sector,
                        uint32_t first_cluster);

/* Returns true only if the directory contains no entries other than . and ... */
bool directory_is_empty(FILE *image, const Fat32BootSector *boot_sector,
                         uint32_t directory_cluster);
