// SPDX-License-Identifier: GPL-3.0-or-later
#include "save_menu.h"

#include <stdint.h>

#include "batch_menu.h"
#include "confirm_page.h"
#include "info_page.h"
#include "menu_text.h"
#include "save_batch.h"

/** A row of a save's information page: its label and the record's field it shows. */
typedef struct
{
    menu_label label;
    int field;
} save_row;

// The rows explore_plugin's Information shows for a save.
static const save_row kSaveRows[] = {
    {{"msg_title", 1}, ROW_FIELD_TITLE},          {{"msg_subtitle", 1}, ROW_FIELD_SUBTITLE},
    {{"msg_updated_date", 1}, ROW_FIELD_UPDATED}, {{"msg_size", 1}, ROW_FIELD_SIZE},
    {{"msg_info_detail", 1}, ROW_FIELD_DETAIL},
};

#define SAVE_ROWS ((int)(sizeof kSaveRows / sizeof kSaveRows[0]))

// The record's fields the delete question shows, in its page's texts.
static const int kDeleteFields[CONFIRM_TEXTS] = {
    [CONFIRM_TITLE] = ROW_FIELD_TITLE,
    [CONFIRM_DATE] = ROW_FIELD_UPDATED,
    [CONFIRM_SIZE] = ROW_FIELD_SIZE,
};

// The delete question, which the Saved Data Utility (ps3_savedata_plugin) asks; that plugin is not
// loaded on the XMB, so the save menu's RCO has a copy under its label.
static const menu_label kDeleteQuestion = {"msg_savedata_delete_ask", 0};

/** Opens the save's information page, its rows' values from the target; 0 when it did not open. */
static int show_information(int view, const menu_target *target)
{
    info_row rows[SAVE_ROWS];
    for (int i = 0; i < SAVE_ROWS; ++i)
    {
        rows[i].label = kSaveRows[i].label;
        rows[i].value = menu_target_field(target, kSaveRows[i].field);
        rows[i].value_units = NULL;
    }
    return info_page_open(view, rows, SAVE_ROWS, XMB_BACKDROP_INFO);
}

/** The delete question's answer: Yes has the app delete the save. */
static void on_delete_answer(int result, void *data)
{
    confirm_page_finish((int)(uintptr_t)data, result, save_batch_of_save, ROW_FIELD_SAVE_NAME);
}

/** Asks whether to delete the save, its texts on the delete page. */
static void ask_delete(int view, const menu_target *target)
{
    confirm_value values[CONFIRM_TEXTS];
    for (int i = 0; i < CONFIRM_TEXTS; ++i)
    {
        values[i].text = menu_target_field(target, kDeleteFields[i]);
        values[i].units = NULL;
    }
    confirm_page_open(view, values, menu_text(&kDeleteQuestion), on_delete_answer);
}

enum menu_end save_menu_run(int view, enum menu_action action, const menu_target *target)
{
    switch (action)
    {
    case MENU_ACTION_COPY:
        return batch_menu_copy_save(view, target);
    case MENU_ACTION_DELETE:
        // A page counts as open either way: the question closes its pages itself, also when its
        // dialog did not open.
        ask_delete(view, target);
        return MENU_END_PAGE_OPEN;
    case MENU_ACTION_INFO:
        return show_information(view, target) ? MENU_END_PAGE_OPEN : MENU_END_CLOSE;
    case MENU_ACTION_DELETE_MULTIPLE:
        return batch_menu_select(view, BATCH_DELETE_SELECTED, target);
    case MENU_ACTION_COPY_MULTIPLE:
        return batch_menu_select(view, BATCH_COPY_SELECTED, target);
    default:
        return MENU_END_CLOSE;
    }
}
