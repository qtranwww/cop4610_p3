#include "rm.h"
#include "directory.h"
#include "fs_helpers.h"
#include "open_file.h"
#include <stdio.h>
#include <string.h>

void remove_file(FILE *image, const Fat32BootSector *boot_sector,
                 uint32_t directory_cluster, const char *filename)
{
    Fat32DirectoryEntry entry;
    DirectorySearchResult result;
    long entry_offset;
    uint32_t first_cluster;

    if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0) {
        fprintf(stderr, "Error: cannot remove '.' or '..'.\n");
        return;
    }

    result = find_directory_entry(image, boot_sector, directory_cluster,
                                  filename, &entry);
    if (result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not search current directory.\n");
        return;
    }
    if (result == DIRECTORY_NOT_FOUND) {
        fprintf(stderr, "Error: file '%s' does not exist.\n", filename);
        return;
    }
    if (is_directory_entry(&entry)) {
        fprintf(stderr, "Error: '%s' is a directory; use rmdir.\n", filename);
        return;
    }

    if (find_open_file(directory_cluster, &entry) != NULL) {
        fprintf(stderr, "Error: close '%s' before removing it.\n", filename);
        return;
    }

    if (!find_directory_entry_offset(image, boot_sector, directory_cluster,
                                     filename, &entry_offset, &entry)) {
        fprintf(stderr, "Error: could not locate '%s'.\n", filename);
        return;
    }

    first_cluster = get_directory_entry_cluster(&entry);

    if (!mark_directory_entry_deleted(image, entry_offset)) {
        fprintf(stderr, "Error: could not remove directory entry for '%s'.\n",
                filename);
        return;
    }

    if (!free_cluster_chain(image, boot_sector, first_cluster)) {
        fprintf(stderr, "Error: file '%s' was unlinked, but its clusters "
                        "could not all be freed.\n", filename);
        return;
    }

    if (fflush(image) != 0)
        fprintf(stderr, "Error: could not flush image changes.\n");
}
