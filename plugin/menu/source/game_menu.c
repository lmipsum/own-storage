// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_menu.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "confirm_page.h"
#include "info_page.h"
#include "menu_text.h"
#include "save_batch.h"
#include "widget_text.h"

// explore_plugin's Information rows for a folder: its name and how many saves it has, as
// "%1 Save" or "%1 Saves", %1 the number.
static const menu_label kFolderLabel = {"msg_folder", 1};
static const menu_label kCountLabel = {"msg_savedata_count", 1};
static const menu_label kOneSave = {"msg_savedata_count_value", 1};
static const menu_label kSaves = {"msg_savedatas_count_value", 1};
// The save menu's own question; the system has none for all of a game's saves in the cloud.
static const menu_label kDeleteAllQuestion = {"msg_owns_delete_all_ask", 0};

#define FOLDER_ROWS 2
// The most digits of a count taken.
#define COUNT_DIGITS_MAX 9

/** Whether a field is a count: digits only, not too many. */
static int is_count(const char *text)
{
    size_t length = 0;
    for (; text[length] != '\0'; ++length)
    {
        if (text[length] < '0' || text[length] > '9' || length >= COUNT_DIGITS_MAX)
        {
            return 0;
        }
    }
    return length > 0;
}

/**
 * The folder's count of saves, as explore_plugin words it: its text for one save or for more.
 * @param units receives it, NUL-ended; WIDGET_TEXT_UNITS
 */
static void count_text(const char *count, unsigned short *units)
{
    const int one = count[0] == '1' && count[1] == '\0';
    menu_text_with_count(one ? &kOneSave : &kSaves, count, units, WIDGET_TEXT_UNITS);
}

/** The delete question's answer: Yes has the app delete the game's saves in the cloud. */
static void on_delete_all_answer(int result, void *data)
{
    confirm_page_finish((int)(uintptr_t)data, result, save_batch_of_game, ROW_FIELD_GAME_ID);
}

enum menu_end game_menu_run(int view, enum menu_action action, const menu_target *target)
{
    if (action == MENU_ACTION_COPY)
    {
        return batch_menu_copy_game(view, target);
    }
    const char *count = menu_target_field(target, ROW_FIELD_COUNT);
    unsigned short count_units[WIDGET_TEXT_UNITS];
    count_text(is_count(count) ? count : "", count_units);
    const info_row rows[FOLDER_ROWS] = {
        {kFolderLabel, menu_target_field(target, ROW_FIELD_TITLE), NULL},
        {kCountLabel, NULL, is_count(count) ? count_units : NULL},
    };
    if (action == MENU_ACTION_INFO)
    {
        return info_page_open(view, rows, FOLDER_ROWS, XMB_BACKDROP_INFO) ? MENU_END_PAGE_OPEN
                                                                          : MENU_END_CLOSE;
    }
    if (action != MENU_ACTION_DELETE)
    {
        return MENU_END_CLOSE;
    }
    // The game where the system has the save's title, the count on the line under it, where the
    // save's date is; a game has no one date or size.
    const confirm_value values[CONFIRM_TEXTS] = {
        [CONFIRM_TITLE] = {menu_target_field(target, ROW_FIELD_TITLE), NULL},
        [CONFIRM_DATE] = {NULL, is_count(count) ? count_units : NULL},
    };
    // A page counts as open either way: the question closes its pages itself, also when its dialog
    // did not open.
    confirm_page_open(view, values, menu_text(&kDeleteAllQuestion), on_delete_all_answer);
    return MENU_END_PAGE_OPEN;
}
