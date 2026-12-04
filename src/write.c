#include "write.h"
#include "directory.h"
#include "fs_helpers.h"
#include "open_file.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

/* Moves to the cluster containing byte offset. Allocates and links clusters
   when the requested position is beyond the current end of the chain. */
static bool get_or_extend_cluster(FILE *image,
                                  const Fat32BootSector *boot_sector,
                                  uint32_t *current_cluster,
                                  uint32_t cluster_index)
{
    for (uint32_t index = 0; index < cluster_index; index++) {
        uint32_t next_cluster;

        if (!get_next_cluster(image, boot_sector, *current_cluster,
                              &next_cluster))
            return false;

        if (is_end_of_cluster_chain(next_cluster)) {
            if (!allocate_cluster(image, boot_sector, &next_cluster))
                return false;
            if (!set_fat_entry(image, boot_sector, *current_cluster,
                               next_cluster)) {
                (void)set_fat_entry(image, boot_sector, next_cluster, 0);
                return false;
            }
        }

        if (!is_valid_cluster(boot_sector, next_cluster))
            return false;

        *current_cluster = next_cluster;
    }

    return true;
}

void write_file(FILE *image, const Fat32BootSector *boot_sector,
                uint32_t directory_cluster, const char *filename,
                const char *text)
{
    OpenFile *open_entry;
    Fat32DirectoryEntry entry;
    long directory_entry_offset;
    size_t text_length = strlen(text);
    size_t cluster_size =
        (size_t)boot_sector->BPB_BytsPerSec * boot_sector->BPB_SecPerClus;
    uint32_t first_cluster;
    uint32_t current_cluster;
    uint32_t end_offset;

    open_entry = get_open_file(image, boot_sector, directory_cluster,
                               filename, &entry);
    if (open_entry == NULL) {
        fprintf(stderr, "Error: '%s' is not open.\n", filename);
        return;
    }

    if (strchr(open_entry->mode, 'w') == NULL) {
        fprintf(stderr, "Error: '%s' was not opened for writing.\n", filename);
        return;
    }

    if (is_directory_entry(&entry)) {
        fprintf(stderr, "Error: cannot write to a directory.\n");
        return;
    }

    if (cluster_size == 0 || text_length > UINT32_MAX - open_entry->offset) {
        fprintf(stderr, "Error: write is too large.\n");
        return;
    }

    if (text_length == 0)
        return;

    end_offset = open_entry->offset + (uint32_t)text_length;
    first_cluster = get_directory_entry_cluster(&entry);

    if (!find_directory_entry_offset(image, boot_sector, directory_cluster,
                                     filename, &directory_entry_offset, &entry)) {
        fprintf(stderr, "Error: could not locate '%s' in its directory.\n",
                filename);
        return;
    }

    if (first_cluster == 0) {
        if (!allocate_cluster(image, boot_sector, &first_cluster)) {
            fprintf(stderr, "Error: no space available to write '%s'.\n",
                    filename);
            return;
        }

        set_directory_entry_cluster(&entry, first_cluster);
        if (fseek(image, directory_entry_offset, SEEK_SET) != 0 ||
            fwrite(&entry, sizeof(entry), 1, image) != 1) {
            (void)set_fat_entry(image, boot_sector, first_cluster, 0);
            fprintf(stderr, "Error: could not update '%s' directory entry.\n",
                    filename);
            return;
        }
    }

    if (!is_valid_cluster(boot_sector, first_cluster)) {
        fprintf(stderr, "Error: '%s' has an invalid first cluster.\n", filename);
        return;
    }

    current_cluster = first_cluster;

    {
        uint32_t cluster_index = open_entry->offset / (uint32_t)cluster_size;
        size_t cluster_offset = open_entry->offset % cluster_size;
        size_t remaining = text_length;
        const char *next_text = text;

        if (!get_or_extend_cluster(image, boot_sector, &current_cluster,
                                   cluster_index)) {
            fprintf(stderr, "Error: could not follow or extend '%s' cluster chain.\n",
                    filename);
            return;
        }

        while (remaining > 0) {
            size_t bytes_to_write = cluster_size - cluster_offset;

            if (bytes_to_write > remaining)
                bytes_to_write = remaining;

            if (fseek(image,
                      get_cluster_byte_offset(boot_sector, current_cluster) +
                          (long)cluster_offset,
                      SEEK_SET) != 0 ||
                fwrite(next_text, 1, bytes_to_write, image) != bytes_to_write) {
                fprintf(stderr, "Error: failed while writing '%s'.\n", filename);
                return;
            }

            next_text += bytes_to_write;
            remaining -= bytes_to_write;
            cluster_offset = 0;

            if (remaining > 0) {
                uint32_t next_cluster;

                if (!get_next_cluster(image, boot_sector, current_cluster,
                                      &next_cluster)) {
                    fprintf(stderr, "Error: could not read '%s' cluster chain.\n",
                            filename);
                    return;
                }

                if (is_end_of_cluster_chain(next_cluster)) {
                    if (!allocate_cluster(image, boot_sector, &next_cluster) ||
                        !set_fat_entry(image, boot_sector, current_cluster,
                                       next_cluster)) {
                        fprintf(stderr, "Error: could not extend '%s'.\n",
                                filename);
                        return;
                    }
                }

                current_cluster = next_cluster;
            }
        }
    }

    if (end_offset > entry.DIR_FileSize)
        entry.DIR_FileSize = end_offset;

    if (fseek(image, directory_entry_offset, SEEK_SET) != 0 ||
        fwrite(&entry, sizeof(entry), 1, image) != 1 ||
        fflush(image) != 0) {
        fprintf(stderr, "Error: could not update '%s' file size.\n", filename);
        return;
    }

    open_entry->offset = end_offset;
}
