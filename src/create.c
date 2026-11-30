#include "create.h"
#include "directory.h"
#include <stdio.h>
#include <string.h>

/* Initializes an empty entry called name if the name is valid and unused. */
static bool prepare_new_entry(FILE *image, const Fat32BootSector *boot_sector,
                              uint32_t parent_cluster, const char *name,
                              Fat32DirectoryEntry *new_entry)
{
    Fat32DirectoryEntry existing_entry;
    DirectorySearchResult search_result;

    memset(new_entry, 0, sizeof(*new_entry));
    if (!set_short_name(new_entry, name)) {
        fprintf(stderr, "Error: '%s' is not a valid name.\n", name);
        return false;
    }

    search_result = find_directory_entry(image, boot_sector, parent_cluster, name,
                                         &existing_entry);
    if (search_result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not search current directory.\n");
        return false;
    }
    if (search_result == DIRECTORY_FOUND) {
        fprintf(stderr, "Error: '%s' already exists.\n", name);
        return false;
    }
    return true;
}

/* Writes the "." and ".." entries at the start of a new directory. */
static bool write_dot_entries(FILE *image, const Fat32BootSector *boot_sector,
                              uint32_t cluster, uint32_t parent_cluster)
{
    Fat32DirectoryEntry entries[2];

    memset(entries, 0, sizeof(entries));
    for (int index = 0; index < 2; index++) {
        memset(entries[index].DIR_Name, ' ', sizeof(entries[index].DIR_Name));
        entries[index].DIR_Attr = ATTR_DIRECTORY;
        entries[index].DIR_Name[0] = '.';
    }
    entries[1].DIR_Name[1] = '.';

    /* ".." must store cluster 0 when the parent is the root directory. */
    if (parent_cluster == boot_sector->BPB_RootClus)
        parent_cluster = 0;
    set_directory_entry_cluster(&entries[0], cluster);
    set_directory_entry_cluster(&entries[1], parent_cluster);

    return fseek(image, get_cluster_byte_offset(boot_sector, cluster), SEEK_SET) == 0 &&
           fwrite(entries, sizeof(entries), 1, image) == 1;
}

void make_directory(FILE *image, const Fat32BootSector *boot_sector,
                    uint32_t parent_cluster, const char *name)
{
    Fat32DirectoryEntry entry;
    uint32_t cluster;

    if (!prepare_new_entry(image, boot_sector, parent_cluster, name, &entry))
        return;
    if (!allocate_cluster(image, boot_sector, &cluster)) {
        fprintf(stderr, "Error: no space left for directory '%s'.\n", name);
        return;
    }

    entry.DIR_Attr = ATTR_DIRECTORY;
    set_directory_entry_cluster(&entry, cluster);
    if (!write_dot_entries(image, boot_sector, cluster, parent_cluster) ||
        !add_directory_entry(image, boot_sector, parent_cluster, &entry)) {
        set_fat_entry(image, boot_sector, cluster, 0);
        fprintf(stderr, "Error: could not create directory '%s'.\n", name);
    }
    if (fflush(image) != 0)
        fprintf(stderr, "Error: could not write to the image.\n");
}

void create_file(FILE *image, const Fat32BootSector *boot_sector,
                 uint32_t parent_cluster, const char *name)
{
    Fat32DirectoryEntry entry;

    if (!prepare_new_entry(image, boot_sector, parent_cluster, name, &entry))
        return;

    entry.DIR_Attr = ATTR_ARCHIVE;
    if (!add_directory_entry(image, boot_sector, parent_cluster, &entry))
        fprintf(stderr, "Error: could not create file '%s'.\n", name);
    if (fflush(image) != 0)
        fprintf(stderr, "Error: could not write to the image.\n");
}
