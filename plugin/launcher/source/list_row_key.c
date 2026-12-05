// SPDX-License-Identifier: GPL-3.0-or-later
#include "list_row_key.h"

#include "file_lines.h"
#include "owns_text.h"

#define URL_SCHEME "xmb://localhost"
#define VIEW_START "<View id=\""
#define ITEMS_START "<Items>"
#define ITEMS_END "</Items>"
#define KEY_ATTRIBUTE " key=\""
#define SOURCE_ATTRIBUTE " src=\""
// The app's lists are a file and a folder deep at most.
#define URL_LEVELS 2
#define URL_BYTES 512
#define VIEW_BYTES 128

/** What a pass over a list file looks for in a view's rows, and what it found. */
typedef struct
{
    const char *view;
    /** The row's place to take, or -1 to take the row of folder_key. */
    int32_t position;
    const char *folder_key;
    int in_view;
    int in_items;
    /** Whether the view's rows ended. */
    int ended;
    int32_t row;
    /** The key or, for a folder, its source; empty when not found. */
    char *found;
    size_t room;
} row_search;

/** Where a text starts in a line; NULL when it is not in it. */
static const char *find(const char *line, const char *text)
{
    for (const char *at = line; *at != '\0'; ++at)
    {
        size_t i = 0;
        while (text[i] != '\0' && at[i] == text[i])
        {
            ++i;
        }
        if (text[i] == '\0')
        {
            return at;
        }
    }
    return NULL;
}

/**
 * Copies an attribute's value of an element's line, its XML entities undone, cut to fit.
 * @return 1 when the line has the attribute
 */
static int attribute(const char *line, const char *name, char *value, size_t room)
{
    static const char *const kEntities[][2] = {
        {"&amp;", "&"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&lt;", "<"}, {"&gt;", ">"}};
    const char *at = find(line, name);
    if (at == NULL || room == 0)
    {
        return 0;
    }
    at += owns_text_length(name);
    size_t length = 0;
    while (*at != '\0' && *at != '"')
    {
        size_t skip = 1;
        const char *put = NULL;
        for (size_t e = 0; e < sizeof kEntities / sizeof kEntities[0] && *at == '&'; ++e)
        {
            const size_t entity = owns_text_length(kEntities[e][0]);
            size_t i = 0;
            while (i < entity && at[i] == kEntities[e][0][i])
            {
                ++i;
            }
            if (i == entity)
            {
                skip = entity;
                put = kEntities[e][1];
            }
        }
        if (length + 1 < room)
        {
            value[length++] = put != NULL ? *put : *at;
        }
        at += skip;
    }
    value[length] = '\0';
    return *at == '"';
}

/** Whether a line opens the view searched for. */
static int opens_view(const char *line, const char *view)
{
    const char *at = find(line, VIEW_START);
    if (at == NULL)
    {
        return 0;
    }
    at += sizeof VIEW_START - 1;
    size_t i = 0;
    while (view[i] != '\0' && at[i] == view[i])
    {
        ++i;
    }
    return view[i] == '\0' && at[i] == '"';
}

/** Takes a line of a list file, and stops at the row searched for. */
static int on_line(char *line, size_t length, void *data)
{
    (void)length;
    row_search *search = (row_search *)data;
    if (line == NULL)
    {
        return 1;
    }
    if (!search->in_view)
    {
        search->in_view = opens_view(line, search->view);
        return 1;
    }
    if (!search->in_items)
    {
        search->in_items = find(line, ITEMS_START) != NULL;
        return 1;
    }
    if (find(line, ITEMS_END) != NULL)
    {
        search->ended = 1;
        return 0;
    }
    char key[LIST_ROW_KEY_BYTES];
    if (!attribute(line, KEY_ATTRIBUTE, key, sizeof key))
    {
        return 1;
    }
    if (search->position >= 0)
    {
        if (search->row++ == search->position)
        {
            owns_text_append(search->found, 0, search->room, key);
            return 0;
        }
        return 1;
    }
    if (owns_text_length(key) == owns_text_length(search->folder_key) &&
        find(key, search->folder_key) == key)
    {
        attribute(line, SOURCE_ATTRIBUTE, search->found, search->room);
        return 0;
    }
    return 1;
}

/**
 * Splits a list's URL into its file, its view and the key of the folder row it was opened from.
 * @return 0 when it is no list of a file's view
 */
static int split_url(const char *url, char *file, char *view, char *folder_key)
{
    const size_t scheme = sizeof URL_SCHEME - 1;
    for (size_t i = 0; i < scheme; ++i)
    {
        if (url[i] != URL_SCHEME[i])
        {
            return 0;
        }
    }
    const char *at = url + scheme;
    size_t length = 0;
    for (; *at != '\0' && *at != '#' && length + 1 < URL_BYTES; ++at)
    {
        file[length++] = *at;
    }
    file[length] = '\0';
    if (*at++ != '#')
    {
        return 0;
    }
    length = 0;
    for (; *at != '\0' && *at != '.' && length + 1 < VIEW_BYTES; ++at)
    {
        view[length++] = *at;
    }
    view[length] = '\0';
    folder_key[0] = '\0';
    if (*at == '.')
    {
        owns_text_append(folder_key, 0, LIST_ROW_KEY_BYTES, at + 1);
    }
    return file[0] != '\0' && view[0] != '\0';
}

/**
 * The file and the view of a list's rows: a folder opened from a row is the view the row's src
 * names.
 * @return 0 when the list's file does not tell them
 */
static int rows_view(const char *url, char *file, char *view)
{
    char current[URL_BYTES];
    owns_text_append(current, 0, sizeof current, url);
    for (int level = 0; level < URL_LEVELS; ++level)
    {
        char folder_key[LIST_ROW_KEY_BYTES];
        if (!split_url(current, file, view, folder_key))
        {
            return 0;
        }
        if (folder_key[0] == '\0')
        {
            return 1;
        }
        char source[URL_BYTES] = "";
        row_search search = {view, -1, folder_key, 0, 0, 0, 0, source, sizeof source};
        file_lines_read(file, on_line, &search);
        if (source[0] == '\0')
        {
            return 0;
        }
        owns_text_append(current, 0, sizeof current, source);
    }
    return 0;
}

int list_row_key(const char *url, int32_t position, char *key)
{
    char file[URL_BYTES];
    char view[VIEW_BYTES];
    if (position < 0 || !rows_view(url, file, view))
    {
        return 0;
    }
    key[0] = '\0';
    row_search search = {view, position, NULL, 0, 0, 0, 0, key, LIST_ROW_KEY_BYTES};
    file_lines_read(file, on_line, &search);
    return key[0] != '\0';
}

int32_t list_row_count(const char *url)
{
    char file[URL_BYTES];
    char view[VIEW_BYTES];
    char none[1] = "";
    if (!rows_view(url, file, view))
    {
        return -1;
    }
    row_search search = {view, INT32_MAX, NULL, 0, 0, 0, 0, none, sizeof none};
    file_lines_read(file, on_line, &search);
    return search.ended ? search.row : -1;
}
