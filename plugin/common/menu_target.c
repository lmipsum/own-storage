// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_target.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stdint.h>

#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "save_folder_name.h"
#include "vsh_types.h"

// The head's letters: the place, the shown view's sort and group; then a tab and the record.
#define PLACE_AT 0
#define SORT_AT 1
#define GROUP_AT 2
#define RECORD_START 4
// A target far bigger than any record the app writes is not read.
#define TARGET_MAX_BYTES (64 * 1024)
// What peek reads: the head, a tab, the kind, a tab, then the key and the save folder's name or
// the game's ID, which fit when they are ones the actions take (save_folder_name.h).
#define PEEK_BYTES 128
// The record's field of the save folder's name, or of the game's ID.
#define NAME_FIELD ROW_FIELD_SAVE_NAME

/** Whether a letter is one of enum menu_place's. */
static int is_place(char letter)
{
    return letter == MENU_PLACE_CLOUD || letter == MENU_PLACE_GAME_FOLDER ||
           letter == MENU_PLACE_OTHER;
}

/** Whether a target's text starts as the launcher writes it: head, tab, kind, tab. */
static int head_valid(const char *text, int64_t length)
{
    return length > RECORD_START + 1 && is_place(text[PLACE_AT]) &&
           (xmb_view_is_sort(text[SORT_AT]) || text[SORT_AT] == XMB_VIEW_UNKNOWN) &&
           (xmb_view_is_group(text[GROUP_AT]) || text[GROUP_AT] == XMB_VIEW_UNKNOWN) &&
           text[RECORD_START - 1] == '\t' && row_record_kind_known(text[RECORD_START]) &&
           text[RECORD_START + 1] == '\t';
}

/**
 * Whether the record's save folder name, or its game's ID, is one the actions on a row take: as
 * the index has it, among the first bytes of a length; a name with an escape is none.
 */
static int record_acts(const char *text, size_t length)
{
    size_t at = RECORD_START;
    for (int field = 0; field < NAME_FIELD && at < length; ++at)
    {
        field += text[at] == '\t';
    }
    size_t end = at;
    while (end < length && text[end] != '\t' && text[end] != '\0')
    {
        ++end;
    }
    return end < length && save_folder_name_valid(text + at, end - at);
}

/** The head of a valid target's text of a length. */
static menu_head head_of(const char *text, size_t length)
{
    const menu_head head = {(enum menu_place)text[PLACE_AT],
                            {text[SORT_AT], text[GROUP_AT]},
                            text[RECORD_START],
                            (uint8_t)record_acts(text, length)};
    return head;
}

/**
 * A target's text as its file holds it.
 * @param length receives its length
 * @return the text on the VSH's heap (vsh_delete); NULL when there was no room
 */
static char *target_text(enum menu_place place, xmb_view shown, const char *record, size_t *length)
{
    const size_t record_length = owns_text_length(record);
    char *text = (char *)vsh_new((unsigned int)(RECORD_START + record_length + 1));
    if (text == NULL)
    {
        return NULL;
    }
    text[PLACE_AT] = (char)place;
    text[SORT_AT] = shown.sort;
    text[GROUP_AT] = shown.group;
    text[RECORD_START - 1] = '\t';
    for (size_t i = 0; i <= record_length; ++i)
    {
        text[RECORD_START + i] = record[i];
    }
    *length = RECORD_START + record_length;
    return text;
}

int menu_target_write(enum menu_place place, xmb_view shown, const char *record)
{
    size_t length = 0;
    char *text = target_text(place, shown, record, &length);
    if (text == NULL)
    {
        return 0;
    }
    const int written = owns_write_file(OWNS_MENU_TARGET, text);
    vsh_delete(text);
    if (!written)
    {
        owns_log("target not written");
        cellFsUnlink(OWNS_MENU_TARGET);
    }
    return written;
}

int menu_target_is(enum menu_place place, xmb_view shown, const char *record)
{
    size_t length = 0;
    char *expected = target_text(place, shown, record, &length);
    // A byte more than expected is read, so that a longer target does not match.
    char *read = expected != NULL ? (char *)vsh_new((unsigned int)length + 2) : NULL;
    int same =
        read != NULL && owns_read_file(OWNS_MENU_TARGET, read, length + 2) == (int64_t)length;
    for (size_t i = 0; same && i < length; ++i)
    {
        same = read[i] == expected[i];
    }
    if (read != NULL)
    {
        vsh_delete(read);
    }
    if (expected != NULL)
    {
        vsh_delete(expected);
    }
    return same;
}

int menu_target_peek(menu_head *head)
{
    char text[PEEK_BYTES];
    const int64_t read = owns_read_file(OWNS_MENU_TARGET, text, sizeof text);
    if (!head_valid(text, read))
    {
        return 0;
    }
    *head = head_of(text, (size_t)read);
    return 1;
}

int menu_target_read(menu_target *target)
{
    target->text = NULL;
    CellFsStat status;
    if (cellFsStat(OWNS_MENU_TARGET, &status) != 0 || status.st_size > TARGET_MAX_BYTES)
    {
        return 0;
    }
    char *text = (char *)vsh_new((unsigned int)status.st_size + 1);
    if (text == NULL)
    {
        return 0;
    }
    int64_t length = owns_read_file(OWNS_MENU_TARGET, text, status.st_size + 1);
    // The record is one line; a line end the file may keep is not part of its last field.
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r'))
    {
        text[--length] = '\0';
    }
    if (!head_valid(text, length))
    {
        vsh_delete(text);
        return 0;
    }
    target->text = text;
    target->head = head_of(text, (size_t)length);
    target->field_count = row_record_split(text + RECORD_START, target->fields, ROW_FIELDS_MAX);
    if (!row_record_valid(target->head.kind, target->field_count))
    {
        menu_target_free(target);
        return 0;
    }
    return 1;
}

void menu_target_free(menu_target *target)
{
    if (target->text != NULL)
    {
        vsh_delete(target->text);
        target->text = NULL;
    }
}

const char *menu_target_field(const menu_target *target, int field)
{
    return field >= 0 && field < target->field_count ? target->fields[field] : "";
}
