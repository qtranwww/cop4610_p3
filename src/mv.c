#include "mv.h"
#include "directory.h"
#include "fs_helpers.h"
#include "open_file.h"
#include <stdio.h>
#include <string.h>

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
    if (result == DIRECTORY_FOUND) {
        fprintf(stderr, "Error: destination '%s' already exists.\n",
                destination);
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

    memcpy(entry.DIR_Name, name_check.DIR_Name, sizeof(entry.DIR_Name));

    if (fseek(image, entry_offset, SEEK_SET) != 0 ||
        fwrite(&entry, sizeof(entry), 1, image) != 1 ||
        fflush(image) != 0) {
        fprintf(stderr, "Error: could not rename '%s'.\n", source);
    }
}
