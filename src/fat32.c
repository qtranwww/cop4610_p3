#include "fat32.h"
#include <stdio.h>
#include <stdlib.h>

#define FAT32_BPB_SIZE 90
#define FAT32_ENTRY_SIZE 4
#define FAT32_CLUSTER_MASK 0x0FFFFFFF
#define FAT32_END_OF_CHAIN 0x0FFFFFF8
#define FAT32_END_MARKER 0x0FFFFFFF
#define FSINFO_FREE_COUNT_OFFSET 488
#define FSINFO_UNKNOWN_COUNT 0xFFFFFFFF

static bool is_valid_fat32_bpb(const Fat32BootSector *boot_sector)
{
    return boot_sector->BPB_BytsPerSec != 0 &&
           boot_sector->BPB_SecPerClus != 0 &&
           boot_sector->BPB_RsvdSecCnt != 0 &&
           boot_sector->BPB_NumFATs != 0 &&
           boot_sector->BPB_RootEntCnt == 0 &&
           boot_sector->BPB_TotSec32 != 0 &&
           boot_sector->BPB_FATSz32 != 0 &&
           boot_sector->BPB_RootClus >= 2;
}

bool load_boot_sector(FILE *image, Fat32BootSector *boot_sector)
{
    long initial_position = ftell(image);
    bool read_succeeded;

    if (initial_position < 0 || sizeof(*boot_sector) != FAT32_BPB_SIZE)
        return false;
    if (fseek(image, 0, SEEK_SET) != 0)
        return false;

    read_succeeded = fread(boot_sector, sizeof(*boot_sector), 1, image) == 1;

    if (fseek(image, initial_position, SEEK_SET) != 0)
        return false;

    return read_succeeded && is_valid_fat32_bpb(boot_sector);
}

uint32_t get_total_sectors(const Fat32BootSector *boot_sector)
{
    if (boot_sector->BPB_TotSec16 != 0)
        return boot_sector->BPB_TotSec16;
    return boot_sector->BPB_TotSec32;
}

uint32_t get_fat_size(const Fat32BootSector *boot_sector)
{
    if (boot_sector->BPB_FATSz16 != 0)
        return boot_sector->BPB_FATSz16;
    return boot_sector->BPB_FATSz32;
}

uint32_t get_root_directory_sectors(const Fat32BootSector *boot_sector)
{
    uint32_t root_directory_bytes = boot_sector->BPB_RootEntCnt * 32;

    return (root_directory_bytes + (boot_sector->BPB_BytsPerSec - 1)) /
           boot_sector->BPB_BytsPerSec;
}

uint32_t get_first_data_sector(const Fat32BootSector *boot_sector)
{
    return boot_sector->BPB_RsvdSecCnt +
           (boot_sector->BPB_NumFATs * get_fat_size(boot_sector)) +
           get_root_directory_sectors(boot_sector);
}

uint32_t get_cluster_count(const Fat32BootSector *boot_sector)
{
    uint32_t data_sectors = get_total_sectors(boot_sector) -
                            get_first_data_sector(boot_sector);

    return data_sectors / boot_sector->BPB_SecPerClus;
}

uint32_t get_fat_entry_count(const Fat32BootSector *boot_sector)
{
    return (get_fat_size(boot_sector) * boot_sector->BPB_BytsPerSec) /
           FAT32_ENTRY_SIZE;
}

uint32_t get_first_sector_of_cluster(const Fat32BootSector *boot_sector, uint32_t cluster)
{
    return ((cluster - 2) * boot_sector->BPB_SecPerClus) +
           get_first_data_sector(boot_sector);
}

long get_cluster_byte_offset(const Fat32BootSector *boot_sector, uint32_t cluster)
{
    return (long)get_first_sector_of_cluster(boot_sector, cluster) *
           boot_sector->BPB_BytsPerSec;
}

bool get_next_cluster(FILE *image, const Fat32BootSector *boot_sector,
                      uint32_t cluster, uint32_t *next_cluster)
{
    long initial_position = ftell(image);
    long fat_offset = (long)boot_sector->BPB_RsvdSecCnt *
                      boot_sector->BPB_BytsPerSec +
                      ((long)cluster * FAT32_ENTRY_SIZE);
    uint32_t fat_entry;
    bool read_succeeded;

    if (initial_position < 0 || fseek(image, fat_offset, SEEK_SET) != 0)
        return false;

    read_succeeded = fread(&fat_entry, sizeof(fat_entry), 1, image) == 1;

    if (fseek(image, initial_position, SEEK_SET) != 0 || !read_succeeded)
        return false;

    *next_cluster = fat_entry & FAT32_CLUSTER_MASK;
    return true;
}

bool is_end_of_cluster_chain(uint32_t cluster)
{
    return cluster >= FAT32_END_OF_CHAIN;
}

bool is_valid_cluster(const Fat32BootSector *boot_sector, uint32_t cluster)
{
    return cluster >= 2 && cluster <= get_cluster_count(boot_sector) + 1 &&
           cluster < get_fat_entry_count(boot_sector);
}

/* Keeps the free cluster count in the FSInfo sector up to date. */
static void update_free_count(FILE *image, const Fat32BootSector *boot_sector, int change)
{
    long offset = (long)boot_sector->BPB_FSInfo * boot_sector->BPB_BytsPerSec +
                  FSINFO_FREE_COUNT_OFFSET;
    uint32_t free_count;

    if (boot_sector->BPB_FSInfo == 0 || boot_sector->BPB_FSInfo == 0xFFFF)
        return;
    if (fseek(image, offset, SEEK_SET) != 0 ||
        fread(&free_count, sizeof(free_count), 1, image) != 1 ||
        free_count == FSINFO_UNKNOWN_COUNT) {
        return;
    }

    free_count += change;
    if (fseek(image, offset, SEEK_SET) == 0)
        fwrite(&free_count, sizeof(free_count), 1, image);
}

/* Writes the entry to every copy of the FAT, keeping the reserved top 4 bits. */
bool set_fat_entry(FILE *image, const Fat32BootSector *boot_sector,
                   uint32_t cluster, uint32_t value)
{
    uint32_t old_value = 0;

    for (int fat = 0; fat < boot_sector->BPB_NumFATs; fat++) {
        long fat_sector = boot_sector->BPB_RsvdSecCnt +
                          (long)fat * get_fat_size(boot_sector);
        long offset = fat_sector * boot_sector->BPB_BytsPerSec +
                      (long)cluster * FAT32_ENTRY_SIZE;
        uint32_t entry;

        if (fseek(image, offset, SEEK_SET) != 0 ||
            fread(&entry, sizeof(entry), 1, image) != 1) {
            return false;
        }
        if (fat == 0)
            old_value = entry & FAT32_CLUSTER_MASK;

        entry = (entry & ~FAT32_CLUSTER_MASK) | (value & FAT32_CLUSTER_MASK);
        if (fseek(image, offset, SEEK_SET) != 0 ||
            fwrite(&entry, sizeof(entry), 1, image) != 1) {
            return false;
        }
    }

    if (old_value == 0 && value != 0)
        update_free_count(image, boot_sector, -1);
    else if (old_value != 0 && value == 0)
        update_free_count(image, boot_sector, 1);
    return true;
}

/* Finds a free cluster, fills it with zeros, and marks it as the end of a chain. */
bool allocate_cluster(FILE *image, const Fat32BootSector *boot_sector,
                      uint32_t *new_cluster)
{
    size_t cluster_size = boot_sector->BPB_BytsPerSec * boot_sector->BPB_SecPerClus;
    uint32_t cluster = 2;
    uint32_t value;
    char *zeros;
    bool succeeded;

    while (true) {
        if (!is_valid_cluster(boot_sector, cluster) ||
            !get_next_cluster(image, boot_sector, cluster, &value)) {
            return false;
        }
        if (value == 0)
            break;
        cluster++;
    }

    zeros = calloc(cluster_size, 1);
    if (zeros == NULL)
        return false;
    succeeded =
        fseek(image, get_cluster_byte_offset(boot_sector, cluster), SEEK_SET) == 0 &&
        fwrite(zeros, cluster_size, 1, image) == 1 &&
        set_fat_entry(image, boot_sector, cluster, FAT32_END_MARKER);
    free(zeros);

    *new_cluster = cluster;
    return succeeded;
}

bool print_file_system_info(FILE *image, const Fat32BootSector *boot_sector)
{
    long initial_position = ftell(image);
    long image_size;

    if (initial_position < 0 || fseek(image, 0, SEEK_END) != 0)
        return false;

    image_size = ftell(image);
    if (fseek(image, initial_position, SEEK_SET) != 0 || image_size < 0)
        return false;

    printf("Position of root cluster: %u\n", boot_sector->BPB_RootClus);
    printf("Bytes per sector: %u\n", boot_sector->BPB_BytsPerSec);
    printf("Sectors per cluster: %u\n", boot_sector->BPB_SecPerClus);
    printf("Total clusters in data region: %u\n", get_cluster_count(boot_sector));
    printf("Entries in one FAT: %u\n", get_fat_entry_count(boot_sector));
    printf("Size of image in bytes: %ld\n", image_size);

    return true;
}
