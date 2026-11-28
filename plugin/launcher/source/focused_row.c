// SPDX-License-Identifier: GPL-3.0-or-later
#include "focused_row.h"

#include <stddef.h>

#include "explore_query.h"
#include "list_files.h"
#include "list_row_key.h"
#include "list_switch.h"
#include "owns_paths.h"
#include "row_index.h"
#include "vsh_types.h"
#include "xmb_focus.h"
#include "xmb_list.h"

// Room for an item's title and description as UTF-8.
#define TITLE_BYTES 256
#define INFO_BYTES 512

/** Where the list the user is on is, by the list file it was opened from, and its view. */
static enum menu_place focused_place(xmb_view *shown)
{
    switch (list_switch_current(shown))
    {
    case LIST_FILE_MENU:
        return MENU_PLACE_CLOUD;
    case LIST_FILE_SAVES:
        return MENU_PLACE_GAME_FOLDER;
    default:
        return MENU_PLACE_OTHER;
    }
}

/**
 * The URL of the list the user is on, when it is one of the app's: a file of the app's lists'
 * folder, the folder row's own among them, which opens the menu's list.
 * @param text receives it, EXPLORE_URL_MAX
 */
static int app_list_url(char *text)
{
    static const char kAppLists[] = "xmb://localhost" OWNS_LIST_DIR;
    explore_url url;
    if (!explore_query_url(&url))
    {
        return 0;
    }
    explore_url_copy(&url, text);
    size_t at = 0;
    while (kAppLists[at] != '\0' && text[at] == kAppLists[at])
    {
        ++at;
    }
    return kAppLists[at] == '\0';
}

/** The key of the focused row of a list of the app's the user is on, by its place in its file. */
static int focused_key(const void *list, char *key)
{
    char text[EXPLORE_URL_MAX];
    return app_list_url(text) && list_row_key(text, xmb_list_focused_index(list), key);
}

int focused_row_on_app_list(void)
{
    char text[EXPLORE_URL_MAX];
    return app_list_url(text);
}

char *focused_row_find(const void *list, void *item)
{
    // A row is known by its title and description together, as the app's index has them.
    char title[TITLE_BYTES];
    char info[INFO_BYTES];
    xmb_item_text(item, ITEM_TITLE_PART, title, sizeof title);
    xmb_item_text(item, ITEM_INFO_PART, info, sizeof info);
    // Rows alike, as two saves of a game stored in the same minute with the same size, are told
    // apart by the focused row's key, found first so that the index is read once.
    char key[LIST_ROW_KEY_BYTES];
    return row_index_find(title, info, focused_key(list, key) ? key : NULL);
}

char *focused_row_record(enum menu_place *place, xmb_view *shown)
{
    void *list = xmb_focused_list();
    void *item = list != NULL ? xmb_list_item(list, xmb_list_focused_index(list)) : NULL;
    if (item == NULL)
    {
        return NULL;
    }
    char *record = focused_row_find(list, item);
    if (record != NULL)
    {
        *place = focused_place(shown);
    }
    return record;
}

int focused_row_is_target(void)
{
    enum menu_place place = MENU_PLACE_OTHER;
    xmb_view shown;
    char *record = focused_row_record(&place, &shown);
    if (record == NULL)
    {
        return 0;
    }
    const int same = menu_target_is(place, shown, record);
    vsh_delete(record);
    return same;
}
