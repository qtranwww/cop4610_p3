#include "rmdir.h"
#include "directory.h"
#include "fs_helpers.h"
#include <stdio.h>
#include <string.h>

void remove_directory(FILE *image, const Fat32BootSector *boot_sector,
                      uint32_t parent_cluster, const char *dirname)
{
    Fat32DirectoryEntry entry;
    DirectorySearchResult result;
    long entry_offset;
    uint32_t directory_cluster;

    if (strcmp(dirname, ".") == 0 || strcmp(dirname, "..") == 0) {
        fprintf(stderr, "Error: cannot remove '.' or '..'.\n");
        return;
    }

    result = find_directory_entry(image, boot_sector, parent_cluster,
                                  dirname, &entry);
    if (result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not search current directory.\n");
        return;
    }
    if (result == DIRECTORY_NOT_FOUND) {
        fprintf(stderr, "Error: directory '%s' does not exist.\n", dirname);
        return;
    }
    if (!is_directory_entry(&entry)) {
        fprintf(stderr, "Error: '%s' is not a directory.\n", dirname);
        return;
    }

    directory_cluster = get_directory_entry_cluster(&entry);
    if (!is_valid_cluster(boot_sector, directory_cluster)) {
        fprintf(stderr, "Error: directory '%s' has an invalid cluster.\n",
                dirname);
        return;
    }

    if (!directory_is_empty(image, boot_sector, directory_cluster)) {
        fprintf(stderr, "Error: directory '%s' is not empty or could not be read.\n",
                dirname);
        return;
    }

    if (!find_directory_entry_offset(image, boot_sector, parent_cluster,
                                     dirname, &entry_offset, &entry)) {
        fprintf(stderr, "Error: could not locate directory '%s'.\n", dirname);
        return;
    }

    if (!mark_directory_entry_deleted(image, entry_offset)) {
        fprintf(stderr, "Error: could not remove directory entry for '%s'.\n",
                dirname);
        return;
    }

    if (!free_cluster_chain(image, boot_sector, directory_cluster)) {
        fprintf(stderr, "Error: directory '%s' was unlinked, but its clusters "
                        "could not all be freed.\n", dirname);
        return;
    }

    if (fflush(image) != 0)
        fprintf(stderr, "Error: could not flush image changes.\n");
}
