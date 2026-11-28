// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's rows, as the Saved Data Utility's menu has them: on the first level's lower list
// what the row's save or game can do; on its upper list what is done with several saves, then the
// sections that change the list's view, each opening a submenu of its choices on that submenu's
// upper list.

#ifndef OWNS_MENU_ROWS_H
#define OWNS_MENU_ROWS_H

#include <stdint.h>

#include "menu_target.h"

/** What a first-level row has the row's save or game do; a game's is done with all its saves. */
enum menu_action
{
    MENU_ACTION_COPY,
    MENU_ACTION_DELETE,
    MENU_ACTION_INFO,
    MENU_ACTION_DELETE_MULTIPLE,
    MENU_ACTION_COPY_MULTIPLE,
    MENU_ACTIONS
};

/** The submenu a first-level row opens. */
enum menu_section
{
    MENU_SECTION_SORT,
    MENU_SECTION_GROUP,
    MENU_SECTIONS
};

/** The first level's lists. */
enum menu_list
{
    MENU_LIST_LOWER,
    MENU_LIST_UPPER
};

/** A first-level row: an action, or a section that opens a submenu. */
typedef struct
{
    /** MENU_ACTIONS for a section's row. */
    enum menu_action action;
    /** MENU_SECTIONS for an action's row. */
    enum menu_section section;
} menu_row;

/** The row count of one of the first level's lists, for the target's kind of row and place. */
int menu_row_count(const menu_head *head, enum menu_list list);

/** A row of one of the first level's lists; neither an action nor a section past the last. */
menu_row menu_row_at(const menu_head *head, enum menu_list list, uint32_t row);

/** A section's submenu row count. */
int menu_choice_count(enum menu_section section);

#endif
