// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin's Menu::open (4.82), which the calls below follow: View::Activate, OptionMenu's
// Open, the level-0 lists' style, the row counts, then the lower list's cursor and focus.
#include "option_menu.h"

#include <stddef.h>
#include <stdint.h>

#include "menu_rows.h"
#include "menu_target.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"
#include "vshcommon.h"
#include "vtable.h"
#include "widget_look.h"
#include "xmb_state.h"

// OptionMenu_Open's arguments, explore_plugin's for its own menu (its parameter block's defaults,
// 0x4b0a0): the levels size themselves, so the first shrinks beside an open submenu.
#define OPEN_STYLE 0x4b4
#define OPEN_SIZED_LEVELS 1
#define OPEN_LAYOUT_METRIC 0
#define OPEN_LABEL_TYPE 0x100
#define MENU_LEVEL 0
#define LOWER_LIST 0
#define UPPER_LIST 1
// PhMenuList's style setter (vtable +0xf4) and explore_plugin's arguments to it.
#define LIST_SET_STYLE_SLOT 0xf4
#define LIST_STYLE 0x64
#define LIST_STYLE_MODE 7
#define LIST_STYLE_METRIC 0x47d

/** Styles one of the first level's lists as explore_plugin does right after the open. */
static void style_list(int list_type)
{
    void *list = OptionMenu_GetMenuList(MENU_LEVEL, list_type);
    if (list == NULL)
    {
        owns_log_value("no menu list", (uint32_t)list_type);
        return;
    }
    typedef int (*set_style)(void *list, int style, int mode, int metric, float value);
    const set_style set = (set_style)virtual_function(list, LIST_SET_STYLE_SLOT);
    set(list, LIST_STYLE, LIST_STYLE_MODE, LIST_STYLE_METRIC, 0.0f);
}

/** Puts the cursor on the first row and gives the lower list the input. */
static void focus_first_row(void)
{
    void *list = OptionMenu_GetMenuList(MENU_LEVEL, LOWER_LIST);
    if (list == NULL)
    {
        owns_log("no lower menu list");
        return;
    }
    PhMenuList_SetSelected(list, 0);
    widget_set_focus(list);
}

int option_menu_open(int view)
{
    // OptionMenu may keep the array, as explore_plugin's is static.
    static const char *const kPlanes[] = {"plane_menu0", "plane_menu1", "plane_menu2"};
    menu_head head;
    if (!menu_target_peek(&head))
    {
        owns_log("no menu target");
        return 0;
    }
    // Before the menu's view takes the input, so that its last page can give it back so.
    xmb_state_save();
    // The menu shows on the active view: without this it opens, but is not drawn.
    View_Activate(view);
    const int result = OptionMenu_Open(view, OWNS_MENU_PAGE, kPlanes, OPEN_STYLE, OPEN_SIZED_LEVELS,
                                       OPEN_LAYOUT_METRIC, OPEN_LABEL_TYPE,
                                       sizeof kPlanes / sizeof kPlanes[0], NULL);
    owns_log_value("option menu opened", (uint32_t)result);
    if (result != 0)
    {
        return 0;
    }
    // Upper, then lower, in explore_plugin's order.
    style_list(UPPER_LIST);
    style_list(LOWER_LIST);
    // Both lists' rows, as explore_plugin sets them (0x5e694).
    OptionMenu_SetItemNum(menu_row_count(&head, MENU_LIST_LOWER), LOWER_LIST, 0);
    OptionMenu_SetItemNum(menu_row_count(&head, MENU_LIST_UPPER), UPPER_LIST, 0);
    focus_first_row();
    return 1;
}
