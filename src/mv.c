#include "mv.h"
#include "directory.h"
#include "fs_helpers.h"
#include "open_file.h"
#include <stdio.h>
#include <string.h>

static bool update_parent_entry(FILE *image,
                                const Fat32BootSector *boot_sector,
                                uint32_t directory_cluster,
                                uint32_t parent_cluster)
{
    Fat32DirectoryEntry parent_entry;
    long parent_offset;

    if (!find_directory_entry_offset(image, boot_sector, directory_cluster,
                                     "..", &parent_offset, &parent_entry)) {
        return false;
    }
    if (parent_cluster == boot_sector->BPB_RootClus)
        parent_cluster = 0;

    set_directory_entry_cluster(&parent_entry, parent_cluster);
    return fseek(image, parent_offset, SEEK_SET) == 0 &&
           fwrite(&parent_entry, sizeof(parent_entry), 1, image) == 1;
}

void move_file_or_directory(FILE *image, const Fat32BootSector *boot_sector,
                            uint32_t directory_cluster, const char *source,
                            const char *destination)
{
    Fat32DirectoryEntry entry;
    Fat32DirectoryEntry destination_entry;
    Fat32DirectoryEntry name_check;
    DirectorySearchResult result;
    long entry_offset;

    if (strcmp(source, ".") == 0 || strcmp(source, "..") == 0 ||
        strcmp(destination, ".") == 0 || strcmp(destination, "..") == 0) {
        fprintf(stderr, "Error: cannot move or rename '.' or '..'.\n");
        return;
    }

    memset(&name_check, 0, sizeof(name_check));
    if (!set_short_name(&name_check, destination)) {
        fprintf(stderr, "Error: '%s' is not a valid destination name.\n",
                destination);
        return;
    }

    result = find_directory_entry(image, boot_sector, directory_cluster,
                                  source, &entry);
    if (result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not search current directory.\n");
        return;
    }
    if (result == DIRECTORY_NOT_FOUND) {
        fprintf(stderr, "Error: '%s' does not exist.\n", source);
        return;
    }

    result = find_directory_entry(image, boot_sector, directory_cluster,
                                  destination, &destination_entry);
    if (result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not check destination name.\n");
        return;
    }
    if (find_open_file(directory_cluster, &entry) != NULL) {
        fprintf(stderr, "Error: close '%s' before renaming it.\n", source);
        return;
    }

    if (!find_directory_entry_offset(image, boot_sector, directory_cluster,
                                     source, &entry_offset, &entry)) {
        fprintf(stderr, "Error: could not locate '%s' in the directory.\n",
                source);
        return;
    }

    if (result == DIRECTORY_FOUND) {
        Fat32DirectoryEntry existing_entry;
        uint32_t destination_cluster;
        long destination_offset;

        if (!is_directory_entry(&destination_entry)) {
            fprintf(stderr, "Error: destination '%s' is a file.\n",
                    destination);
            return;
        }
        if (directory_name_matches(&entry, destination)) {
            fprintf(stderr, "Error: source and destination are the same.\n");
            return;
        }

        destination_cluster = get_directory_entry_cluster(&destination_entry);
        result = find_directory_entry(image, boot_sector, destination_cluster,
                                      source, &existing_entry);
        if (result == DIRECTORY_SEARCH_ERROR) {
            fprintf(stderr, "Error: could not search destination directory.\n");
            return;
        }
        if (result == DIRECTORY_FOUND) {
            fprintf(stderr, "Error: '%s' already exists in '%s'.\n",
                    source, destination);
            return;
        }
        if (!add_directory_entry(image, boot_sector, destination_cluster,
                                 &entry)) {
            fprintf(stderr, "Error: could not move '%s' into '%s'.\n",
                    source, destination);
            return;
        }
        if (!find_directory_entry_offset(image, boot_sector,
                                         destination_cluster, source,
                                         &destination_offset, NULL)) {
            fprintf(stderr, "Error: could not locate moved entry '%s'.\n",
                    source);
            return;
        }
        if (is_directory_entry(&entry) &&
            !update_parent_entry(image, boot_sector,
                                 get_directory_entry_cluster(&entry),
                                 destination_cluster)) {
            (void)mark_directory_entry_deleted(image, destination_offset);
            fprintf(stderr, "Error: could not update parent of '%s'.\n", source);
            return;
        }
        if (!mark_directory_entry_deleted(image, entry_offset)) {
            (void)mark_directory_entry_deleted(image, destination_offset);
            if (is_directory_entry(&entry)) {
                (void)update_parent_entry(image, boot_sector,
                                          get_directory_entry_cluster(&entry),
                                          directory_cluster);
            }
            fprintf(stderr, "Error: could not remove original entry '%s'.\n",
                    source);
            return;
        }
        if (fflush(image) != 0)
            fprintf(stderr, "Error: could not flush image changes.\n");
        return;
    }

    memcpy(entry.DIR_Name, name_check.DIR_Name, sizeof(entry.DIR_Name));

    if (fseek(image, entry_offset, SEEK_SET) != 0 ||
        fwrite(&entry, sizeof(entry), 1, image) != 1 ||
        fflush(image) != 0) {
        fprintf(stderr, "Error: could not rename '%s'.\n", source);
    }
}
