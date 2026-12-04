#include "fs_helpers.h"
#include <string.h>

bool find_directory_entry_offset(FILE *image,
                                 const Fat32BootSector *boot_sector,
                                 uint32_t directory_cluster,
                                 const char *name,
                                 long *entry_offset,
                                 Fat32DirectoryEntry *entry_result)
{
    long original_position = ftell(image);
    uint32_t cluster = directory_cluster;
    uint32_t cluster_limit = get_cluster_count(boot_sector);
    uint32_t entries_per_cluster =
        ((uint32_t)boot_sector->BPB_BytsPerSec *
         boot_sector->BPB_SecPerClus) / FAT32_DIRECTORY_ENTRY_SIZE;

    if (original_position < 0 || entries_per_cluster == 0)
        return false;

    for (uint32_t visited = 0; visited < cluster_limit; visited++) {
        long offset;

        if (!is_valid_cluster(boot_sector, cluster))
            break;

        offset = get_cluster_byte_offset(boot_sector, cluster);
        for (uint32_t index = 0; index < entries_per_cluster; index++) {
            Fat32DirectoryEntry entry;

            if (fseek(image, offset, SEEK_SET) != 0 ||
                fread(&entry, sizeof(entry), 1, image) != 1)
                goto failure;

            if (is_end_of_directory(&entry))
                goto not_found;

            if (!is_deleted_entry(&entry) &&
                !is_long_name_entry(&entry) &&
                !is_volume_label_entry(&entry) &&
                directory_name_matches(&entry, name)) {
                *entry_offset = offset;
                if (entry_result != NULL)
                    *entry_result = entry;
                if (fseek(image, original_position, SEEK_SET) != 0)
                    return false;
                return true;
            }

            offset += FAT32_DIRECTORY_ENTRY_SIZE;
        }

        {
            uint32_t next_cluster;

            if (!get_next_cluster(image, boot_sector, cluster, &next_cluster))
                goto failure;
            if (is_end_of_cluster_chain(next_cluster))
                goto not_found;
            cluster = next_cluster;
        }
    }

failure:
    (void)fseek(image, original_position, SEEK_SET);
    return false;

not_found:
    if (fseek(image, original_position, SEEK_SET) != 0)
        return false;
    return false;
}

bool mark_directory_entry_deleted(FILE *image, long entry_offset)
{
    long original_position = ftell(image);
    uint8_t deleted_marker = 0xE5;
    bool succeeded;

    if (original_position < 0)
        return false;

    succeeded = fseek(image, entry_offset, SEEK_SET) == 0 &&
                fwrite(&deleted_marker, sizeof(deleted_marker), 1, image) == 1;

    if (fseek(image, original_position, SEEK_SET) != 0)
        return false;
    return succeeded;
}

bool free_cluster_chain(FILE *image, const Fat32BootSector *boot_sector,
                        uint32_t first_cluster)
{
    uint32_t cluster = first_cluster;
    uint32_t cluster_limit = get_cluster_count(boot_sector);

    if (cluster == 0)
        return true;

    for (uint32_t visited = 0; visited < cluster_limit; visited++) {
        uint32_t next_cluster;

        if (!is_valid_cluster(boot_sector, cluster))
            return false;
        if (!get_next_cluster(image, boot_sector, cluster, &next_cluster))
            return false;
        if (!set_fat_entry(image, boot_sector, cluster, 0))
            return false;

        if (is_end_of_cluster_chain(next_cluster))
            return true;

        cluster = next_cluster;
    }

    /* A chain that exceeds the number of data clusters is corrupt or cyclic. */
    return false;
}

bool directory_is_empty(FILE *image, const Fat32BootSector *boot_sector,
                         uint32_t directory_cluster)
{
    long original_position = ftell(image);
    uint32_t cluster = directory_cluster;
    uint32_t cluster_limit = get_cluster_count(boot_sector);
    uint32_t entries_per_cluster =
        ((uint32_t)boot_sector->BPB_BytsPerSec *
         boot_sector->BPB_SecPerClus) / FAT32_DIRECTORY_ENTRY_SIZE;
    bool empty = false;

    if (original_position < 0 || entries_per_cluster == 0)
        return false;

    for (uint32_t visited = 0; visited < cluster_limit; visited++) {
        long offset;

        if (!is_valid_cluster(boot_sector, cluster))
            goto done;

        offset = get_cluster_byte_offset(boot_sector, cluster);
        for (uint32_t index = 0; index < entries_per_cluster; index++) {
            Fat32DirectoryEntry entry;

            if (fseek(image, offset, SEEK_SET) != 0 ||
                fread(&entry, sizeof(entry), 1, image) != 1)
                goto done;

            if (is_end_of_directory(&entry)) {
                empty = true;
                goto done;
            }

            if (!is_deleted_entry(&entry) &&
                !is_long_name_entry(&entry) &&
                !is_volume_label_entry(&entry) &&
                entry.DIR_Name[0] != '.') {
                empty = false;
                goto done;
            }

            offset += FAT32_DIRECTORY_ENTRY_SIZE;
        }

        {
            uint32_t next_cluster;

            if (!get_next_cluster(image, boot_sector, cluster, &next_cluster))
                goto done;
            if (is_end_of_cluster_chain(next_cluster)) {
                empty = true;
                goto done;
            }
            cluster = next_cluster;
        }
    }

done:
    if (fseek(image, original_position, SEEK_SET) != 0)
        return false;
    return empty;
}
