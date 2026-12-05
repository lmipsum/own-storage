// SPDX-License-Identifier: GPL-3.0-or-later
// The console's file calls that the plugins' tested code makes, as the tests' stand-in has them
// (Stubs.h): a console path is read from a folder of the PC's.
#ifndef OWNS_TEST_CELL_FS_FILE_API_H
#define OWNS_TEST_CELL_FS_FILE_API_H

#include <stdint.h>

#define CELL_FS_O_RDONLY 0x000000
#define CELL_FS_O_WRONLY 0x000001
#define CELL_FS_O_CREAT 0x000040
#define CELL_FS_O_TRUNC 0x000200

typedef struct
{
    uint64_t st_size;
} CellFsStat;

typedef struct
{
    uint8_t d_type;
    uint8_t d_namlen;
    char d_name[256];
} CellFsDirent;

#define CELL_FS_TYPE_DIRECTORY 1
#define CELL_FS_TYPE_REGULAR 2

typedef struct
{
    CellFsStat attribute;
    CellFsDirent entry_name;
} CellFsDirectoryEntry;

int cellFsOpen(const char *path, int flags, int *file, const void *arg, uint64_t size);
int cellFsRead(int file, void *buffer, uint64_t bytes, uint64_t *read);
int cellFsWrite(int file, const void *buffer, uint64_t bytes, uint64_t *written);
int cellFsClose(int file);
int cellFsStat(const char *path, CellFsStat *status);
int cellFsUnlink(const char *path);
int cellFsRename(const char *from, const char *to);
int cellFsOpendir(const char *path, int *directory);
int cellFsReaddir(int directory, CellFsDirent *entry, uint64_t *read);
int cellFsGetDirectoryEntries(int directory, CellFsDirectoryEntry *entries, uint32_t entries_size,
                              uint32_t *data_count);
int cellFsClosedir(int directory);

#endif
