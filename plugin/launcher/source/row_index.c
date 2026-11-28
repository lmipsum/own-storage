// SPDX-License-Identifier: GPL-3.0-or-later
#include "row_index.h"

#include <stddef.h>
#include <stdint.h>

#include "file_lines.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "row_record.h"
#include "vsh_types.h"

/** What a pass over the index looks for, and what it found. */
typedef struct
{
    const char *title;
    const char *info;
    /** The focused row's key, which tells rows alike apart; NULL when not known. */
    const char *key;
    uint32_t matches;
    uint32_t keyed_matches;
    /** A copy of the first record that matched, on the VSH's heap; NULL when none or no room. */
    char *found;
    /** A copy of the first record that matched with the key; NULL when none or no room. */
    char *keyed;
} index_search;

/** Which of a search's matches a record [line, end) is. */
enum record_match
{
    MATCH_NONE,
    MATCH_TEXTS,
    MATCH_TEXTS_AND_KEY,
};

/**
 * Whether a record is a game's or a save's row with the search's title and description, and key;
 * a row the index keeps no title of by its key alone
 * (row_record_found_by_key).
 */
static enum record_match record_matches(const char *line, const char *end,
                                        const index_search *search)
{
    const char *starts[ROW_FIELDS_MAX];
    const char *ends[ROW_FIELDS_MAX];
    const int count = row_record_fields(line, end, starts, ends, ROW_FIELDS_MAX);
    const char kind = ends[ROW_FIELD_KIND] - starts[ROW_FIELD_KIND] == 1 ? *line : '\0';
    if (row_record_found_by_key(kind))
    {
        return row_record_valid(kind, count) && search->key != NULL &&
                       row_field_equals(starts[ROW_FIELD_KEY], ends[ROW_FIELD_KEY], search->key)
                   ? MATCH_TEXTS_AND_KEY
                   : MATCH_NONE;
    }
    if (!row_record_valid(kind, count) ||
        !row_field_equals(starts[ROW_FIELD_TITLE], ends[ROW_FIELD_TITLE], search->title) ||
        !row_field_equals(starts[ROW_FIELD_INFO], ends[ROW_FIELD_INFO], search->info))
    {
        return MATCH_NONE;
    }
    return search->key != NULL &&
                   row_field_equals(starts[ROW_FIELD_KEY], ends[ROW_FIELD_KEY], search->key)
               ? MATCH_TEXTS_AND_KEY
               : MATCH_TEXTS;
}

/** A record of a length as a NUL-ended copy on the VSH's heap; NULL without room. */
static char *copy_record(const char *line, size_t length)
{
    char *copy = (char *)vsh_new((unsigned int)length + 1);
    if (copy != NULL)
    {
        for (size_t i = 0; i <= length; ++i)
        {
            copy[i] = line[i];
        }
    }
    return copy;
}

/** Takes a record of the index: counts it, and keeps the first of each kind of match. */
static int on_record(char *line, size_t length, void *data)
{
    index_search *search = (index_search *)data;
    // A line too long to read (file_lines.h) is no row the app writes; the others still tell.
    const enum record_match match =
        line != NULL ? record_matches(line, line + length, search) : MATCH_NONE;
    if (match != MATCH_NONE && ++search->matches == 1)
    {
        search->found = copy_record(line, length);
    }
    if (match == MATCH_TEXTS_AND_KEY && ++search->keyed_matches == 1)
    {
        search->keyed = copy_record(line, length);
    }
    return 1;
}

/** Frees a copy kept by a search unless it is the one handed out. */
static void free_unless(char *copy, const char *kept)
{
    if (copy != NULL && copy != kept)
    {
        vsh_delete(copy);
    }
}

char *row_index_find(const char *title, const char *info, const char *key)
{
    index_search search = {title, info, key, 0, 0, NULL, NULL};
    const int read = file_lines_read(OWNS_ROWS_FILE, on_record, &search);
    owns_log_value("rows matching", search.matches);
    if (!read)
    {
        owns_log("no row index");
    }
    char *record = NULL;
    if (read && search.matches == 1)
    {
        record = search.found;
    }
    else if (read && search.keyed_matches == 1)
    {
        record = search.keyed;
    }
    free_unless(search.found, record);
    free_unless(search.keyed, record);
    return record;
}
