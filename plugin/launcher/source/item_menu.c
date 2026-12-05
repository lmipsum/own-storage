// SPDX-License-Identifier: GPL-3.0-or-later
#include "item_menu.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "focused_row.h"
#include "menu_target.h"
#include "menu_view.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "row_record.h"
#include "vsh_types.h"

/**
 * Leaves the target for the XMB item the user is on and loads the save menu's view, when the item
 * is one of the app's rows of a kind the button opens it for.
 * @param opens whether the button opens the view for a row of a kind (row_record.h)
 */
static void open_for(int (*opens)(char kind))
{
    // The target is there from the menu's request until its end: a second press while the view
    // still loads must not load it again.
    if (menu_view_loaded() || owns_file_exists(OWNS_MENU_TARGET))
    {
        return;
    }
    enum menu_place place = MENU_PLACE_OTHER;
    xmb_view shown;
    char *record = focused_row_record(&place, &shown);
    if (record == NULL)
    {
        return;
    }
    const int written = opens(record[0]) && menu_target_write(place, shown, record);
    vsh_delete(record);
    if (written && !menu_view_load())
    {
        cellFsUnlink(OWNS_MENU_TARGET);
    }
}

/** Whether a row has an options menu: every row of the app's but the one X acts on. */
static int has_options(char kind)
{
    return kind != ROW_RECORD_UPLOAD;
}

/** Whether a row is the one that copies the user's saves to the cloud. */
static int is_upload(char kind)
{
    return kind == ROW_RECORD_UPLOAD;
}

void item_menu_open_for_focused_item(void)
{
    open_for(has_options);
}

void item_menu_open_for_upload_row(void)
{
    // X is pressed on every row of the XMB; the row index is read only on the app's lists.
    if (focused_row_on_app_list())
    {
        open_for(is_upload);
    }
}
