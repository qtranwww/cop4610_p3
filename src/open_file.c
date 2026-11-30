#include "open_file.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static OpenFile open_files[MAX_OPEN_FILES];

/* Looks up a file by name, printing an error if it is missing or is a directory. */
static bool find_file(FILE *image, const Fat32BootSector *boot_sector,
                      uint32_t directory_cluster, const char *name,
                      Fat32DirectoryEntry *entry)
{
    DirectorySearchResult search_result =
        find_directory_entry(image, boot_sector, directory_cluster, name, entry);

    if (search_result == DIRECTORY_SEARCH_ERROR) {
        fprintf(stderr, "Error: could not search current directory.\n");
        return false;
    }
    if (search_result == DIRECTORY_NOT_FOUND) {
        fprintf(stderr, "Error: file '%s' does not exist.\n", name);
        return false;
    }
    if (is_directory_entry(entry)) {
        fprintf(stderr, "Error: '%s' is a directory.\n", name);
        return false;
    }
    return true;
}

static bool parse_number(const char *text, uint32_t *number)
{
    unsigned long long value;

    for (size_t index = 0; text[index] != '\0'; index++) {
        if (!isdigit((unsigned char)text[index]))
            return false;
    }

    value = strtoull(text, NULL, 10);
    if (value > UINT32_MAX)
        return false;
    *number = (uint32_t)value;
    return true;
}

OpenFile *find_open_file(uint32_t directory_cluster, const Fat32DirectoryEntry *entry)
{
    char name[FAT32_SHORT_NAME_LENGTH];

    format_short_name(entry, name);
    for (int index = 0; index < MAX_OPEN_FILES; index++) {
        if (open_files[index].in_use &&
            open_files[index].directory_cluster == directory_cluster &&
            strcmp(open_files[index].name, name) == 0) {
            return &open_files[index];
        }
    }
    return NULL;
}

/* Returns the open file called name, or prints an error and returns NULL. */
OpenFile *get_open_file(FILE *image, const Fat32BootSector *boot_sector,
                        uint32_t directory_cluster, const char *name,
                        Fat32DirectoryEntry *entry)
{
    OpenFile *file;

    if (!find_file(image, boot_sector, directory_cluster, name, entry))
        return NULL;

    file = find_open_file(directory_cluster, entry);
    if (file == NULL)
        fprintf(stderr, "Error: file '%s' is not open.\n", name);
    return file;
}

void open_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name,
               const char *flags, const char *path)
{
    Fat32DirectoryEntry entry;

    if (strcmp(flags, "-r") != 0 && strcmp(flags, "-w") != 0 &&
        strcmp(flags, "-rw") != 0 && strcmp(flags, "-wr") != 0) {
        fprintf(stderr, "Error: '%s' is not a valid mode.\n", flags);
        return;
    }
    if (!find_file(image, boot_sector, directory_cluster, name, &entry))
        return;
    if (find_open_file(directory_cluster, &entry) != NULL) {
        fprintf(stderr, "Error: file '%s' is already open.\n", name);
        return;
    }

    for (int index = 0; index < MAX_OPEN_FILES; index++) {
        OpenFile *file = &open_files[index];

        if (file->in_use)
            continue;
        file->in_use = true;
        file->directory_cluster = directory_cluster;
        file->offset = 0;
        format_short_name(&entry, file->name);
        strcpy(file->mode, flags + 1);
        strcpy(file->path, path);
        return;
    }

    fprintf(stderr, "Error: cannot open more than %d files.\n", MAX_OPEN_FILES);
}

void close_file(FILE *image, const Fat32BootSector *boot_sector,
                uint32_t directory_cluster, const char *name)
{
    Fat32DirectoryEntry entry;
    OpenFile *file = get_open_file(image, boot_sector, directory_cluster, name, &entry);

    if (file != NULL)
        file->in_use = false;
}

void list_open_files(void)
{
    bool found = false;

    for (int index = 0; index < MAX_OPEN_FILES; index++) {
        OpenFile *file = &open_files[index];

        if (!file->in_use)
            continue;
        if (!found)
            printf("%-6s %-13s %-5s %-11s %s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
        found = true;
        printf("%-6d %-13s %-5s %-11u %s\n", index, file->name, file->mode,
               file->offset, file->path);
    }

    if (!found)
        printf("No files are open.\n");
}

void seek_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name, const char *offset_text)
{
    Fat32DirectoryEntry entry;
    uint32_t offset;
    OpenFile *file = get_open_file(image, boot_sector, directory_cluster, name, &entry);

    if (file == NULL)
        return;
    if (!parse_number(offset_text, &offset)) {
        fprintf(stderr, "Error: '%s' is not a valid offset.\n", offset_text);
        return;
    }
    if (offset > entry.DIR_FileSize) {
        fprintf(stderr, "Error: offset is larger than the size of '%s'.\n", name);
        return;
    }
    file->offset = offset;
}

/* Copies size bytes starting at offset in the cluster chain into buffer. */
static bool read_cluster_chain(FILE *image, const Fat32BootSector *boot_sector,
                               uint32_t cluster, uint32_t offset,
                               uint32_t size, char *buffer)
{
    uint32_t cluster_size = boot_sector->BPB_BytsPerSec * boot_sector->BPB_SecPerClus;

    while (size > 0) {
        if (!is_valid_cluster(boot_sector, cluster))
            return false;

        if (offset >= cluster_size) {
            offset -= cluster_size;
        } else {
            long position = get_cluster_byte_offset(boot_sector, cluster) + offset;
            uint32_t amount = cluster_size - offset;

            if (amount > size)
                amount = size;
            if (fseek(image, position, SEEK_SET) != 0 ||
                fread(buffer, 1, amount, image) != amount) {
                return false;
            }
            buffer += amount;
            size -= amount;
            offset = 0;
        }

        if (size > 0 && !get_next_cluster(image, boot_sector, cluster, &cluster))
            return false;
    }
    return true;
}

void read_file(FILE *image, const Fat32BootSector *boot_sector,
               uint32_t directory_cluster, const char *name, const char *size_text)
{
    Fat32DirectoryEntry entry;
    uint32_t size;
    char *buffer;
    OpenFile *file = get_open_file(image, boot_sector, directory_cluster, name, &entry);

    if (file == NULL)
        return;
    if (strchr(file->mode, 'r') == NULL) {
        fprintf(stderr, "Error: file '%s' is not open for reading.\n", name);
        return;
    }
    if (!parse_number(size_text, &size)) {
        fprintf(stderr, "Error: '%s' is not a valid size.\n", size_text);
        return;
    }

    if (size > entry.DIR_FileSize - file->offset)
        size = entry.DIR_FileSize - file->offset;
    if (size == 0)
        return;

    buffer = malloc(size);
    if (buffer == NULL) {
        fprintf(stderr, "Error: not enough memory to read '%s'.\n", name);
        return;
    }

    if (read_cluster_chain(image, boot_sector, get_directory_entry_cluster(&entry),
                           file->offset, size, buffer)) {
        fwrite(buffer, 1, size, stdout);
        putchar('\n');
        file->offset += size;
    } else {
        fprintf(stderr, "Error: could not read '%s'.\n", name);
    }
    free(buffer);
}
