// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_ended.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stdint.h>

#include "heap_address.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"

/** Whether a name starts with a stem. */
static int has_stem(const char *name, const char *stem)
{
    size_t i = 0;
    while (stem[i] != '\0' && name[i] == stem[i])
    {
        ++i;
    }
    return stem[i] == '\0';
}

/** A file's path in OWNS_TMP_DIRECTORY; 0 when it does not fit. */
static size_t tmp_path(const char *name, char *path, size_t room)
{
    size_t length = owns_text_append(path, 0, room, OWNS_TMP_DIRECTORY "/");
    length = owns_text_append(path, length, room, name);
    return length == owns_text_length(OWNS_TMP_DIRECTORY "/") + owns_text_length(name) ? length : 0;
}

size_t batch_ended_path(const char *stem, const void *object, char *path, size_t room)
{
    size_t length = tmp_path(stem, path, room);
    const size_t before = length;
    length = length > 0 ? heap_address_put_hex(path, length, room, object) : 0;
    return length > before ? length : 0;
}

int batch_ended_hand_over(const void *object)
{
    char writing[BATCH_ENDED_PATH_BYTES];
    char ended[BATCH_ENDED_PATH_BYTES];
    if (batch_ended_path(BATCH_ENDED_WRITING_STEM, object, writing, sizeof writing) == 0 ||
        batch_ended_path(BATCH_ENDED_STEM, object, ended, sizeof ended) == 0)
    {
        return 0;
    }
    if (!heap_address_write(writing, object) || cellFsRename(writing, ended) != 0)
    {
        cellFsUnlink(writing);
        owns_log("ended batch not handed over");
        return 0;
    }
    return 1;
}

/** What a pass over the directory does with each file of a stem. */
typedef void (*file_action)(const char *path, const char *name, size_t size,
                            batch_ended_free free_object);

/** Passes each file of a stem in OWNS_TMP_DIRECTORY to an action. */
static void each_file(const char *stem, file_action action, size_t size,
                      batch_ended_free free_object)
{
    int directory;
    if (cellFsOpendir(OWNS_TMP_DIRECTORY, &directory) != 0)
    {
        return;
    }
    CellFsDirent entry;
    uint64_t read = 0;
    while (cellFsReaddir(directory, &entry, &read) == 0 && read > 0)
    {
        char path[BATCH_ENDED_PATH_BYTES];
        if (has_stem(entry.d_name, stem) && tmp_path(entry.d_name, path, sizeof path) > 0)
        {
            action(path, entry.d_name, size, free_object);
        }
    }
    cellFsClosedir(directory);
}

/** A file an earlier round saw: its object is freed, if it reads back as written, and it goes. */
static void free_seen(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)name;
    void *object = heap_address_read(path, (uint32_t)size);
    cellFsUnlink(path);
    if (object != NULL)
    {
        free_object(object);
    }
    else
    {
        owns_log("ended batch file not as written");
    }
}

/** A file that ended since the last round: it is seen now, and freed on the next. */
static void mark_seen(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)size;
    (void)free_object;
    char seen_name[BATCH_ENDED_PATH_BYTES];
    size_t length = owns_text_append(seen_name, 0, sizeof seen_name, BATCH_ENDED_SEEN_STEM);
    length = owns_text_append(seen_name, length, sizeof seen_name,
                              name + owns_text_length(BATCH_ENDED_STEM));
    char seen[BATCH_ENDED_PATH_BYTES];
    if (tmp_path(seen_name, seen, sizeof seen) == 0 || cellFsRename(path, seen) != 0)
    {
        owns_log("ended batch not marked seen");
    }
}

/** Takes a file away whatever it holds. */
static void take_away(const char *path, const char *name, size_t size, batch_ended_free free_object)
{
    (void)name;
    (void)size;
    (void)free_object;
    cellFsUnlink(path);
}

void batch_ended_round(size_t size, batch_ended_free free_object)
{
    // Two passes, the seen first: a file renamed seen in this round is never freed in it.
    each_file(BATCH_ENDED_SEEN_STEM, free_seen, size, free_object);
    each_file(BATCH_ENDED_STEM, mark_seen, size, free_object);
}

void batch_ended_forget(void)
{
    static const char *const kStems[] = {BATCH_ENDED_WRITING_STEM, BATCH_ENDED_STEM,
                                         BATCH_ENDED_SEEN_STEM};
    for (size_t i = 0; i < sizeof kStems / sizeof kStems[0]; ++i)
    {
        each_file(kStems[i], take_away, 0, NULL);
    }
}
