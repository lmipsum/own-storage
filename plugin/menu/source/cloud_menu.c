// SPDX-License-Identifier: GPL-3.0-or-later
#include "cloud_menu.h"

#include <stddef.h>

#include "info_page.h"
#include "menu_text.h"
#include "row_record.h"

// explore_plugin's Information row for its Online Storage, its free space and size.
static const menu_label kFreeSpaceLabel = {"msg_space", 1};
// What explore_plugin shows for a value it does not know.
static const char kNotKnown[] = "-";

enum menu_end cloud_menu_run(int view, enum menu_action action, const menu_target *target)
{
    if (action != MENU_ACTION_INFO)
    {
        return MENU_END_CLOSE;
    }
    const char *free_space = menu_target_field(target, ROW_FIELD_INFO);
    const info_row rows[] = {
        {kFreeSpaceLabel, free_space != NULL && free_space[0] != '\0' ? free_space : kNotKnown,
         NULL},
    };
    // The Saved Data Utility shows it over its own pages' looks, not explore_plugin's Information.
    return info_page_open(view, rows, (int)(sizeof rows / sizeof rows[0]), XMB_BACKDROP_UTILITY)
               ? MENU_END_PAGE_OPEN
               : MENU_END_CLOSE;
}
