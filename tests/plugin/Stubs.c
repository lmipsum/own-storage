// SPDX-License-Identifier: GPL-3.0-or-later
#include "Stubs.h"

#include <cell/fs/cell_fs_file_api.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "vsh_types.h"

#define PATH_BYTES 1024
#define DIRECTORIES 4

static char g_root[PATH_BYTES];
static size_t g_read_cap;
static int g_open_files;
static int g_opens;
static int g_blocks;
static size_t g_bytes;
static size_t g_peak;
static DIR *g_directories[DIRECTORIES];
// The PC's path of each open directory, which its entries' sizes are read under.
static char g_directory_paths[DIRECTORIES][PATH_BYTES];

void stub_fs_set_root(const char *root)
{
    snprintf(g_root, sizeof g_root, "%s", root);
}

void stub_fs_set_read_cap(size_t bytes)
{
    g_read_cap = bytes;
}

int stub_fs_opens(void)
{
    return g_opens;
}

int stub_fs_open_files(void)
{
    return g_open_files;
}

int stub_heap_blocks(void)
{
    return g_blocks;
}

size_t stub_heap_bytes(void)
{
    return g_bytes;
}

size_t stub_heap_take_peak(void)
{
    const size_t peak = g_peak;
    g_peak = g_bytes;
    return peak;
}

/** The PC path of a console path. */
static const char *pc_path(const char *path, char *pc)
{
    snprintf(pc, PATH_BYTES, "%s%s", g_root, path);
    return pc;
}

int cellFsOpen(const char *path, int flags, int *file, const void *arg, uint64_t size)
{
    (void)arg;
    (void)size;
    char pc[PATH_BYTES];
    int mode = (flags & CELL_FS_O_WRONLY) ? O_WRONLY : O_RDONLY;
    mode |= (flags & CELL_FS_O_CREAT) ? O_CREAT : 0;
    mode |= (flags & CELL_FS_O_TRUNC) ? O_TRUNC : 0;
    *file = open(pc_path(path, pc), mode, 0644);
    if (*file < 0)
    {
        return -1;
    }
    ++g_open_files;
    ++g_opens;
    return 0;
}

int cellFsRead(int file, void *buffer, uint64_t bytes, uint64_t *read_bytes)
{
    if (g_read_cap > 0 && bytes > g_read_cap)
    {
        bytes = g_read_cap;
    }
    const ssize_t got = read(file, buffer, (size_t)bytes);
    if (got < 0)
    {
        return -1;
    }
    *read_bytes = (uint64_t)got;
    return 0;
}

int cellFsWrite(int file, const void *buffer, uint64_t bytes, uint64_t *written)
{
    const ssize_t put = write(file, buffer, (size_t)bytes);
    *written = put < 0 ? 0 : (uint64_t)put;
    return put < 0 ? -1 : 0;
}

int cellFsClose(int file)
{
    --g_open_files;
    return close(file);
}

int cellFsStat(const char *path, CellFsStat *status)
{
    char pc[PATH_BYTES];
    struct stat found;
    if (stat(pc_path(path, pc), &found) != 0)
    {
        return -1;
    }
    status->st_size = (uint64_t)found.st_size;
    return 0;
}

int cellFsUnlink(const char *path)
{
    char pc[PATH_BYTES];
    return unlink(pc_path(path, pc));
}

/** A block with its size in front, so that a delete can count its bytes. */
typedef union
{
    size_t size;
    max_align_t alignment;
} block_head;

void *vsh_new(unsigned int size)
{
    block_head *head = (block_head *)malloc(sizeof(block_head) + size);
    if (head == NULL)
    {
        return NULL;
    }
    head->size = size;
    ++g_blocks;
    g_bytes += size;
    if (g_bytes > g_peak)
    {
        g_peak = g_bytes;
    }
    return head + 1;
}

void vsh_delete(void *block)
{
    if (block == NULL)
    {
        return;
    }
    block_head *head = (block_head *)block - 1;
    --g_blocks;
    g_bytes -= head->size;
    free(head);
}

int cellFsRename(const char *from, const char *to)
{
    char pc_from[PATH_BYTES];
    char pc_to[PATH_BYTES];
    return rename(pc_path(from, pc_from), pc_path(to, pc_to));
}

int cellFsOpendir(const char *path, int *directory)
{
    char pc[PATH_BYTES];
    for (int i = 0; i < DIRECTORIES; ++i)
    {
        if (g_directories[i] == NULL)
        {
            g_directories[i] = opendir(pc_path(path, pc));
            snprintf(g_directory_paths[i], PATH_BYTES, "%s", pc);
            *directory = i;
            return g_directories[i] != NULL ? 0 : -1;
        }
    }
    return -1;
}

int cellFsReaddir(int directory, CellFsDirent *entry, uint64_t *read_bytes)
{
    const struct dirent *found = readdir(g_directories[directory]);
    *read_bytes = 0;
    if (found != NULL)
    {
        snprintf(entry->d_name, sizeof entry->d_name, "%s", found->d_name);
        entry->d_namlen = (uint8_t)strlen(entry->d_name);
        *read_bytes = sizeof *entry;
    }
    return 0;
}

int cellFsGetDirectoryEntries(int directory, CellFsDirectoryEntry *entries, uint32_t entries_size,
                              uint32_t *data_count)
{
    *data_count = 0;
    const uint32_t room = entries_size / sizeof *entries;
    while (*data_count < room)
    {
        const struct dirent *found = readdir(g_directories[directory]);
        if (found == NULL)
        {
            break;
        }
        CellFsDirectoryEntry *entry = &entries[(*data_count)++];
        memset(entry, 0, sizeof *entry);
        snprintf(entry->entry_name.d_name, sizeof entry->entry_name.d_name, "%s", found->d_name);
        entry->entry_name.d_namlen = (uint8_t)strlen(entry->entry_name.d_name);
        char path[2 * PATH_BYTES];
        snprintf(path, sizeof path, "%s/%s", g_directory_paths[directory], found->d_name);
        struct stat status;
        if (stat(path, &status) == 0)
        {
            entry->entry_name.d_type =
                S_ISDIR(status.st_mode) ? CELL_FS_TYPE_DIRECTORY : CELL_FS_TYPE_REGULAR;
            entry->attribute.st_size = (uint64_t)status.st_size;
        }
    }
    return 0;
}

int cellFsClosedir(int directory)
{
    const int closed = closedir(g_directories[directory]);
    g_directories[directory] = NULL;
    return closed;
}
