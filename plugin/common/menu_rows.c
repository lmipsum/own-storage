// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_rows.h"

#include <stddef.h>

#include "row_record.h"
#include "xmb_view.h"

#define COUNT(table) ((int)(sizeof table / sizeof table[0]))
#define ACTION_ROW(action) {action, MENU_SECTIONS}
#define SECTION_ROW(section) {MENU_ACTIONS, section}

/** A list's rows, in their order. */
typedef struct
{
    const menu_row *rows;
    int count;
} row_table;

static const menu_row kLowerRows[] = {
    ACTION_ROW(MENU_ACTION_COPY),
    ACTION_ROW(MENU_ACTION_DELETE),
    ACTION_ROW(MENU_ACTION_INFO),
};
static const menu_row kSaveUpperRows[] = {
    ACTION_ROW(MENU_ACTION_DELETE_MULTIPLE),
    ACTION_ROW(MENU_ACTION_COPY_MULTIPLE),
    SECTION_ROW(MENU_SECTION_SORT),
    SECTION_ROW(MENU_SECTION_GROUP),
};
// As the Saved Data Utility's Online Storage row: Information alone.
static const menu_row kCloudLowerRows[] = {
    ACTION_ROW(MENU_ACTION_INFO),
};
static const menu_row kGameUpperRows[] = {
    SECTION_ROW(MENU_SECTION_SORT),
    SECTION_ROW(MENU_SECTION_GROUP),
};

/** The rows a list can have for a kind of row (ROW_RECORD_SAVE, _GAME or _CLOUD). */
static row_table list_rows(char kind, enum menu_list list)
{
    if (kind == ROW_RECORD_CLOUD)
    {
        return list == MENU_LIST_LOWER ? (row_table){kCloudLowerRows, COUNT(kCloudLowerRows)}
                                       : (row_table){NULL, 0};
    }
    if (kind != ROW_RECORD_SAVE && kind != ROW_RECORD_GAME)
    {
        return (row_table){NULL, 0};
    }
    if (list == MENU_LIST_LOWER)
    {
        return (row_table){kLowerRows, COUNT(kLowerRows)};
    }
    return kind == ROW_RECORD_SAVE ? (row_table){kSaveUpperRows, COUNT(kSaveUpperRows)}
                                   : (row_table){kGameUpperRows, COUNT(kGameUpperRows)};
}

/**
 * Whether a row is offered for the target: the group only where the saves in the cloud are
 * listed, as the Saved Data Utility offers none in a game's folder (measured), and only in the
 * app's own lists, which it switches; Copy and Delete need a save folder name they can take.
 */
static int row_offered(menu_row row, const menu_head *head)
{
    if (row.action == MENU_ACTION_COPY || row.action == MENU_ACTION_DELETE)
    {
        return head->acts;
    }
    return row.section != MENU_SECTION_GROUP || head->place == MENU_PLACE_CLOUD;
}

int menu_row_count(const menu_head *head, enum menu_list list)
{
    const row_table table = list_rows(head->kind, list);
    int count = 0;
    for (int i = 0; i < table.count; ++i)
    {
        count += row_offered(table.rows[i], head);
    }
    return count;
}

menu_row menu_row_at(const menu_head *head, enum menu_list list, uint32_t row)
{
    const row_table table = list_rows(head->kind, list);
    uint32_t offered = 0;
    for (int i = 0; i < table.count; ++i)
    {
        if (row_offered(table.rows[i], head) && offered++ == row)
        {
            return table.rows[i];
        }
    }
    return (menu_row){MENU_ACTIONS, MENU_SECTIONS};
}

int menu_choice_count(enum menu_section section)
{
    return section == MENU_SECTION_SORT    ? XMB_VIEW_SORTS
           : section == MENU_SECTION_GROUP ? XMB_VIEW_GROUPS
                                           : 0;
}
