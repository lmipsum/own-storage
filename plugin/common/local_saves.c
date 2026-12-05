// SPDX-License-Identifier: GPL-3.0-or-later
// A PARAM.SFO (little-endian): "\0PSF", its version, where its keys and its values start and how
// many entries it has, then an entry of 16 bytes each: its key's offset (2 bytes), its format (2),
// its value's length (4) and room (4), and its value's offset (4). The batch is made in paf's job
// as the user asks for the selection page, so the folders are read in one pass, a folder's entries
// with their sizes at once (cellFsGetDirectoryEntries), and each save keeps only the bytes of its
// texts.
#include "local_saves.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "owns_paths.h"
#include "owns_text.h"
#include "save_folder_name.h"
#include "vsh_types.h"

#define PATH_BYTES 128
#define KILOBYTE 1024u
#define SFO_FILE "PARAM.SFO"
// A PARAM.SFO is a few kilobytes; one far larger is not read.
#define SFO_MAX_BYTES (64u * 1024u)
#define SFO_MAGIC 0x46535000u
#define SFO_HEADER_BYTES 20u
#define SFO_ENTRY_BYTES 16u
#define SFO_TEXT 0x0204u
#define SFO_INTEGER 0x0404u
#define SFO_ATTRIBUTE "ATTRIBUTE"
#define SFO_TITLE "TITLE"
#define SFO_NO_DUPLICATE 1u
#define TITLE_BYTES (LOCAL_SAVES_TITLE_MAX + 1)
// The entries a folder is read by at a time, the savedata folder's and a save folder's.
#define ENTRIES_AT_ONCE 16
// The room the saves and their texts are first read into, which doubles as it fills.
#define FIRST_SAVES 64
#define FIRST_TEXT_BYTES 4096

/** A little-endian word of 2 or 4 bytes. */
static uint32_t little(const uint8_t *at, int bytes)
{
    uint32_t value = 0;
    for (int i = bytes - 1; i >= 0; --i)
    {
        value = (value << 8) | at[i];
    }
    return value;
}

/** Whether the key at an offset of a PARAM.SFO's bytes is a text, NUL-ended within them. */
static int key_is(const uint8_t *sfo, size_t bytes, size_t at, const char *key)
{
    size_t i = 0;
    while (at + i < bytes && key[i] != '\0' && sfo[at + i] == (uint8_t)key[i])
    {
        ++i;
    }
    return key[i] == '\0' && at + i < bytes && sfo[at + i] == 0;
}

/** A PARAM.SFO's value of a key and a format, wholly within its bytes. */
typedef struct
{
    const uint8_t *bytes;
    size_t length;
} sfo_value;

/** Finds a PARAM.SFO's value of a key; its length is 0 when there is none of the format. */
static sfo_value find_value(const uint8_t *sfo, size_t bytes, const char *key, uint32_t format)
{
    const sfo_value none = {NULL, 0};
    if (bytes < SFO_HEADER_BYTES || little(sfo, 4) != SFO_MAGIC)
    {
        return none;
    }
    const size_t keys = little(sfo + 8, 4);
    const size_t values = little(sfo + 12, 4);
    const size_t entries = little(sfo + 16, 4);
    for (size_t e = 0; e < entries && SFO_HEADER_BYTES + (e + 1) * SFO_ENTRY_BYTES <= bytes; ++e)
    {
        const uint8_t *entry = sfo + SFO_HEADER_BYTES + e * SFO_ENTRY_BYTES;
        if (!key_is(sfo, bytes, keys + little(entry, 2), key))
        {
            continue;
        }
        const size_t at = values + little(entry + 12, 4);
        const size_t length = little(entry + 4, 4);
        if (little(entry + 2, 2) != format || at > bytes || length > bytes - at)
        {
            return none;
        }
        const sfo_value found = {sfo + at, length};
        return found;
    }
    return none;
}

int local_saves_sfo_locked(const uint8_t *sfo, size_t bytes)
{
    const sfo_value attribute = find_value(sfo, bytes, SFO_ATTRIBUTE, SFO_INTEGER);
    return attribute.length >= 4 && (little(attribute.bytes, 4) & SFO_NO_DUPLICATE) != 0;
}

size_t local_saves_sfo_title(const uint8_t *sfo, size_t bytes, char *title, size_t room)
{
    const sfo_value text = find_value(sfo, bytes, SFO_TITLE, SFO_TEXT);
    size_t length = 0;
    while (length < text.length && length + 1 < room && text.bytes[length] != 0)
    {
        title[length] = (char)text.bytes[length];
        ++length;
    }
    if (room > 0)
    {
        title[length] = '\0';
    }
    return length;
}

uint32_t local_saves_file_kilobytes(uint64_t bytes)
{
    return (uint32_t)((bytes + KILOBYTE - 1) / KILOBYTE);
}

/** A path of a folder and a name in it; 0 when it does not fit. */
static size_t join(char *path, const char *folder, const char *name)
{
    size_t length = owns_text_append(path, 0, PATH_BYTES, folder);
    length = owns_text_append(path, length, PATH_BYTES, "/");
    length = owns_text_append(path, length, PATH_BYTES, name);
    return length == owns_text_length(folder) + 1 + owns_text_length(name) ? length : 0;
}

/**
 * Reads a save folder's PARAM.SFO of a size: whether the save cannot be copied, as it is broken or
 * its game forbids it, and the game's title.
 * @param title receives the title, TITLE_BYTES; empty when it cannot be read
 */
static int read_sfo(const char *sfo_path, uint64_t size, char *title)
{
    title[0] = '\0';
    if (size > SFO_MAX_BYTES)
    {
        return 1;
    }
    uint8_t *sfo = (uint8_t *)vsh_new((unsigned int)size + 1);
    if (sfo == NULL)
    {
        return 1;
    }
    const int64_t read = owns_read_file(sfo_path, (char *)sfo, size + 1);
    const size_t bytes = read > 0 ? (size_t)read : 0;
    const int broken = bytes < SFO_HEADER_BYTES || little(sfo, 4) != SFO_MAGIC;
    const int locked = broken || local_saves_sfo_locked(sfo, bytes);
    local_saves_sfo_title(sfo, bytes, title, TITLE_BYTES);
    vsh_delete(sfo);
    return locked;
}

/** Whether two texts are the same. */
static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b)
    {
        ++a;
        ++b;
    }
    return *a == *b;
}

/** What a save folder holds: its size, each file in whole kilobytes, and its PARAM.SFO's. */
typedef struct
{
    uint32_t kilobytes;
    int has_sfo;
    uint64_t sfo_bytes;
} folder_files;

/** Reads a save folder's files with their sizes; 0 when it cannot be opened. */
static int read_folder(const char *folder, CellFsDirectoryEntry *entries, folder_files *files)
{
    int directory = -1;
    if (cellFsOpendir(folder, &directory) != 0)
    {
        return 0;
    }
    *files = (folder_files){0, 0, 0};
    uint32_t count = 0;
    while (cellFsGetDirectoryEntries(directory, entries, ENTRIES_AT_ONCE * sizeof *entries,
                                     &count) == 0 &&
           count > 0)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            if (entries[i].entry_name.d_type != CELL_FS_TYPE_REGULAR)
            {
                continue;
            }
            files->kilobytes += local_saves_file_kilobytes(entries[i].attribute.st_size);
            if (same_text(entries[i].entry_name.d_name, SFO_FILE))
            {
                files->has_sfo = 1;
                files->sfo_bytes = entries[i].attribute.st_size;
            }
        }
    }
    cellFsClosedir(directory);
    return 1;
}

/** A save as it is read: where its texts are among the texts read, its size and its lock. */
typedef struct
{
    uint32_t name_at;
    uint32_t title_at;
    uint32_t date_at;
    uint32_t kilobytes;
    uint8_t locked;
} read_save;

/** The saves read so far, and their texts, in blocks that grow as they fill. */
typedef struct
{
    read_save *saves;
    size_t save_room;
    uint32_t count;
    char *texts;
    size_t text_bytes;
    size_t text_room;
} saves_read;

/**
 * Makes a block hold at least a size, keeping the bytes it holds.
 * @return 0 without room on the heap, and the block is as it was
 */
static int grow(void **block, size_t used, size_t *room, size_t needed)
{
    if (needed <= *room)
    {
        return 1;
    }
    const size_t bigger = *room * 2 > needed ? *room * 2 : needed;
    char *grown = (char *)vsh_new((unsigned int)bigger);
    if (grown == NULL)
    {
        return 0;
    }
    for (size_t i = 0; i < used; ++i)
    {
        grown[i] = ((const char *)*block)[i];
    }
    if (*block != NULL)
    {
        vsh_delete(*block);
    }
    *block = grown;
    *room = bigger;
    return 1;
}

/**
 * Keeps a text with its NUL in a room of a size, cut to it.
 * @return its place among the texts; -1 without room on the heap
 */
static int64_t keep_text(saves_read *read, const char *text, size_t room)
{
    const size_t at = read->text_bytes;
    if (!grow((void **)&read->texts, at, &read->text_room, at + room))
    {
        return -1;
    }
    owns_text_append(read->texts + at, 0, room, text);
    read->text_bytes += room;
    return (int64_t)at;
}

/**
 * Reads a save folder of the savedata folder as a save of the batch: every folder of a name a save
 * folder can have, whether or not the system's list shows it (made_rows.h).
 * @return 0 without room on the heap
 */
static int read_one(saves_read *read, const char *savedata, const char *name,
                    CellFsDirectoryEntry *entries)
{
    char folder[PATH_BYTES];
    char sfo[PATH_BYTES];
    folder_files files;
    if (!save_folder_name_valid(name, owns_text_length(name)) ||
        join(folder, savedata, name) == 0 || join(sfo, folder, SFO_FILE) == 0 ||
        !read_folder(folder, entries, &files))
    {
        return 1;
    }
    if (!grow((void **)&read->saves, read->count * sizeof(read_save), &read->save_room,
              (read->count + 1) * sizeof(read_save)))
    {
        return 0;
    }
    char title[TITLE_BYTES] = "";
    // A save without a PARAM.SFO is broken.
    const int locked = !files.has_sfo || read_sfo(sfo, files.sfo_bytes, title) ||
                       same_text(name, OWNS_PROFILE_SAVE);
    const int64_t name_at = keep_text(read, name, owns_text_length(name) + 1);
    const int64_t title_at = keep_text(read, title, owns_text_length(title) + 1);
    // Empty until the save's row tells it (local_saves_set_date).
    const int64_t date_at = keep_text(read, "", LOCAL_SAVES_DATE_BYTES);
    if (name_at < 0 || title_at < 0 || date_at < 0)
    {
        return 0;
    }
    read->saves[read->count++] = (read_save){(uint32_t)name_at, (uint32_t)title_at,
                                             (uint32_t)date_at, files.kilobytes, (uint8_t)locked};
    return 1;
}

/**
 * Reads the savedata folder's saves.
 * @param entries room for the savedata folder's entries, then for a save folder's
 * @return 0 when it cannot be read whole
 */
static int read_all(saves_read *read, const char *savedata, CellFsDirectoryEntry *entries)
{
    int directory = -1;
    if (cellFsOpendir(savedata, &directory) != 0)
    {
        return 0;
    }
    int whole = 1;
    uint32_t count = 0;
    while (whole &&
           cellFsGetDirectoryEntries(directory, entries, ENTRIES_AT_ONCE * sizeof *entries,
                                     &count) == 0 &&
           count > 0)
    {
        for (uint32_t i = 0; whole && i < count; ++i)
        {
            if (entries[i].entry_name.d_type == CELL_FS_TYPE_DIRECTORY)
            {
                whole = read_one(read, savedata, entries[i].entry_name.d_name,
                                 entries + ENTRIES_AT_ONCE);
            }
        }
    }
    cellFsClosedir(directory);
    return whole;
}

/** The batch of the saves read, in one block with their texts; NULL without room on the heap. */
static save_batch *batch_of(const saves_read *read)
{
    const size_t saves_bytes = sizeof(save_batch) + read->count * sizeof(batch_save);
    save_batch *batch = (save_batch *)vsh_new((unsigned int)(saves_bytes + read->text_bytes));
    if (batch == NULL)
    {
        return NULL;
    }
    char *bytes = (char *)batch;
    for (size_t i = 0; i < saves_bytes; ++i)
    {
        bytes[i] = 0;
    }
    char *texts = bytes + saves_bytes;
    for (size_t i = 0; i < read->text_bytes; ++i)
    {
        texts[i] = read->texts[i];
    }
    batch->count = read->count;
    for (uint32_t i = 0; i < read->count; ++i)
    {
        const read_save *from = &read->saves[i];
        batch_save *save = &batch->saves[i];
        save->name = texts + from->name_at;
        save->title = texts + from->title_at;
        save->updated = texts + from->date_at;
        save->size = "";
        save->kilobytes = from->kilobytes;
        save->locked = from->locked;
        // Until the selection list shows it (save_batch.h).
        save->unseen = 1;
    }
    return batch;
}

save_batch *local_saves_of(const char *savedata)
{
    CellFsDirectoryEntry *entries =
        (CellFsDirectoryEntry *)vsh_new(2 * ENTRIES_AT_ONCE * sizeof(CellFsDirectoryEntry));
    saves_read read = {NULL, 0, 0, NULL, 0, 0};
    const int whole =
        entries != NULL &&
        grow((void **)&read.saves, 0, &read.save_room, FIRST_SAVES * sizeof(read_save)) &&
        grow((void **)&read.texts, 0, &read.text_room, FIRST_TEXT_BYTES) &&
        read_all(&read, savedata, entries);
    save_batch *batch = whole && read.count > 0 ? batch_of(&read) : NULL;
    void *blocks[] = {entries, read.saves, read.texts};
    for (size_t i = 0; i < sizeof blocks / sizeof blocks[0]; ++i)
    {
        if (blocks[i] != NULL)
        {
            vsh_delete(blocks[i]);
        }
    }
    return batch;
}

void local_saves_set_date(save_batch *batch, uint32_t save, const char *date)
{
    if (save < batch->count)
    {
        // The batch's own room for it (read_one), which only this writes.
        owns_text_append((char *)batch->saves[save].updated, 0, LOCAL_SAVES_DATE_BYTES, date);
    }
}
