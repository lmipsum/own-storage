// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_menu.h"

#include <stddef.h>
#include <stdint.h>
#include <sys/systime.h>

#include "app_action.h"
#include "batch_tick.h"
#include "button_hints.h"
#include "conflict_page.h"
#include "copy_conflict.h"
#include "destination_list.h"
#include "destination_page.h"
#include "list_page.h"
#include "local_saves.h"
#include "menu_text.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "question_dialog.h"
#include "select_page.h"

// The copy action's first line: "copy:user:" and 8 digits.
#define ACTION_LINE_BYTES 32

// The Saved Data Utility's texts, which the XMB's plugins have none like; the save menu's RCO has
// a copy under their labels.
static const menu_label kDeleteQuestion = {"msg_savedata_delete_plural_ask", 0};
static const menu_label kCopyQuestion = {"msg_savedata_copy_ask2", 0};
static const menu_label kCancelQuestion = {"msg_copy_cancel_ask", 0};
static const menu_label kRefusal = {"msg_error_same_savedata_cannot_copy", 0};
static const menu_label kCopyError = {"msg_error_copy", 0};

/** Takes the flow's pages away, ends it, and ends the menu. */
static void finish(batch_flow *flow, enum menu_end end)
{
    const int view = flow->view;
    select_page_end_query(flow);
    batch_flow_take_down(flow);
    menu_close_pages(view, MENU_PAGES_BATCH, end);
    batch_flow_release(flow);
    // The launcher frees the flow from here on.
    batch_flow_end(flow);
}

/**
 * The copy action's first line for the flow's destination: the cloud's for the user's saves.
 * @return its length; 0 when it does not fit
 */
static size_t copy_line(const batch_flow *flow, char *text, size_t room)
{
    if (flow->chosen.kind == DESTINATION_CLOUD)
    {
        const size_t length = owns_text_append(text, 0, room, APP_ACTION_UPLOAD_SAVES);
        return length == owns_text_length(APP_ACTION_UPLOAD_SAVES) ? length : 0;
    }
    return app_action_copy_line(&flow->chosen, text, room);
}

/** Leaves the copy of the saves still selected for the app, and ends; none left ends only. */
static void finish_copy(batch_flow *flow)
{
    char first_line[ACTION_LINE_BYTES];
    uint32_t kilobytes = 0;
    const int copied = copy_line(flow, first_line, sizeof first_line) > 0 &&
                       save_batch_selected(flow->saves, &kilobytes) > 0 &&
                       app_action_write_batch(first_line, flow->saves);
    finish(flow, copied ? MENU_END_START_APP : MENU_END_CLOSE);
}

/**
 * Goes through the saves the destination has already, a conflict page each, then leaves the copy
 * of those still selected for the app.
 */
static void start_conflicts(batch_flow *flow)
{
    flow->conflict = copy_conflict_next(&flow->chosen, flow->saves, 0);
    flow->conflicts = copy_conflict_count(&flow->chosen, flow->saves);
    if (flow->conflict >= flow->saves->count)
    {
        finish_copy(flow);
    }
    else if (!conflict_page_show(flow))
    {
        finish(flow, MENU_END_CLOSE);
    }
}

/** Opens the selection page; the flow ends when it does not open. */
static void show_selection(batch_flow *flow)
{
    if (!select_page_open(flow))
    {
        finish(flow, MENU_END_CLOSE);
    }
}

/** Opens the destination chooser; the flow ends when it does not open. */
static void show_destinations(batch_flow *flow)
{
    if (!destination_page_open(flow))
    {
        owns_log("destinations not opened");
        finish(flow, MENU_END_CLOSE);
    }
}

/** Opens a question over the pages; the flow ends when its dialog does not open. */
static void ask(batch_flow *flow, const menu_label *text, enum question_kind kind,
                question_answer on_answer)
{
    flow->step = BATCH_STEP_QUESTION;
    if (question_dialog_open(flow->view, menu_text(text), kind, on_answer) == NULL)
    {
        finish(flow, MENU_END_CLOSE);
        return;
    }
    batch_tick_dialog_opened(flow);
}

/** The open flow, for a question's answer, which comes once its dialog is gone. */
static batch_flow *answered_flow(void)
{
    question_dialog_answered();
    batch_flow *flow = batch_flow_open();
    if (flow == NULL)
    {
        owns_log("no batch for the answer");
    }
    return flow;
}

/**
 * The delete question's answer, as the Saved Data Utility takes it (its 0x1e8d0): Yes leaves the
 * delete for the app, O returns to the selection, No ends.
 */
static void on_delete_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = answered_flow();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_BACK)
    {
        select_page_resume(flow);
        return;
    }
    const int deleted =
        result == QUESTION_YES && app_action_write_batch(APP_ACTION_DELETE_SAVES, flow->saves);
    finish(flow, deleted ? MENU_END_START_APP : MENU_END_CLOSE);
}

/** The copy's error is read: the flow ends, as the system's copy ends at its error. */
static void on_copy_error_read(int result, void *data)
{
    (void)result;
    (void)data;
    batch_flow *flow = answered_flow();
    if (flow != NULL)
    {
        finish(flow, MENU_END_CLOSE);
    }
}

/**
 * The question whether to copy the user's saves to the cloud, answered as the delete question is:
 * Yes copies them, the saves the cloud has after a conflict page each; O returns to the selection;
 * No ends.
 */
static void on_copy_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = answered_flow();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_BACK)
    {
        select_page_resume(flow);
        return;
    }
    if (result != QUESTION_YES)
    {
        finish(flow, MENU_END_CLOSE);
        return;
    }
    list_page_close_dialog(flow);
    // The cloud's saves are read once for every save the copy asks of. Unread, the copy would not
    // know which saves it replaces there, so it ends at the system's copy error without asking the
    // app for anything.
    flow->chosen.saves = save_batch_of_cloud();
    if (flow->chosen.saves == NULL)
    {
        owns_log("the cloud's saves not read");
        ask(flow, &kCopyError, QUESTION_NOTICE, on_copy_error_read);
        return;
    }
    start_conflicts(flow);
}

/** The single save's refusal is read: the chooser it was over takes the input again. */
static void on_refusal_read(int result, void *data)
{
    (void)result;
    (void)data;
    batch_flow *flow = answered_flow();
    if (flow == NULL)
    {
        return;
    }
    flow->step = BATCH_STEP_DESTINATION;
    list_page_dim_dialog(flow, 0);
    button_hints_show(BACK_HINT_BACK);
    // The dialog takes the input back to its own page once this handler is done.
    flow->refocus_list_dialog = 1;
}

/** The question whether to cancel the copy: Yes ends the flow, No returns to the conflict. */
static void on_cancel_answer(int result, void *data)
{
    (void)data;
    batch_flow *flow = answered_flow();
    if (flow == NULL)
    {
        return;
    }
    if (result == QUESTION_YES)
    {
        finish(flow, MENU_END_CLOSE);
        return;
    }
    conflict_page_resume(flow);
}

/** Starts a flow on the list page; its first page follows. NULL when it did not start. */
static batch_flow *start(int view, enum batch_kind kind, save_batch *saves)
{
    if (saves == NULL)
    {
        owns_log("no saves for the batch");
        return NULL;
    }
    batch_flow *flow = batch_flow_start(view, kind, saves);
    if (flow != NULL)
    {
        list_page_open(view);
        batch_tick_start(flow);
    }
    return flow;
}

enum menu_end batch_menu_copy_save(int view, const menu_target *target)
{
    batch_flow *flow = start(view, BATCH_COPY_SAVE,
                             save_batch_of_save(menu_target_field(target, ROW_FIELD_SAVE_NAME)));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    show_destinations(flow);
    return MENU_END_PAGE_OPEN;
}

enum menu_end batch_menu_copy_game(int view, const menu_target *target)
{
    batch_flow *flow = start(view, BATCH_COPY_GAME,
                             save_batch_of_game(menu_target_field(target, ROW_FIELD_GAME_ID)));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    show_destinations(flow);
    return MENU_END_PAGE_OPEN;
}

/**
 * The view of the saves to choose from with the saves of the row's list, as the app's
 * XmbSelectView names it: all saves, or a game folder's, in the list's sort.
 * @return 0 when the row's game ID names no view (save_batch_view_id)
 */
static size_t selection_view(const menu_target *target, char *view_id, size_t room)
{
    const char sort =
        xmb_view_is_sort(target->head.shown.sort) ? target->head.shown.sort : xmb_view_read().sort;
    const char *game_id = target->head.place == MENU_PLACE_GAME_FOLDER
                              ? menu_target_field(target, ROW_FIELD_SAVE_GAME_ID)
                              : NULL;
    return save_batch_view_id(sort, game_id, view_id, room);
}

enum menu_end batch_menu_select(int view, enum batch_kind kind, const menu_target *target)
{
    char view_id[BATCH_VIEW_BYTES];
    if (selection_view(target, view_id, sizeof view_id) == 0)
    {
        owns_log("no selection view for the row");
        return MENU_END_CLOSE;
    }
    batch_flow *flow = start(view, kind, save_batch_of_view(view_id));
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    owns_text_append(flow->select_view, 0, sizeof flow->select_view, view_id);
    flow->start_row = save_batch_index(flow->saves, menu_target_field(target, ROW_FIELD_SAVE_NAME));
    show_selection(flow);
    return MENU_END_PAGE_OPEN;
}

enum menu_end batch_menu_upload(int view)
{
    destination user;
    char savedata[BATCH_FILE_BYTES];
    const size_t length = destination_current_user(&user)
                              ? destination_save_folder(&user, "", savedata, sizeof savedata)
                              : 0;
    if (length == 0)
    {
        owns_log("no user's savedata");
        return MENU_END_CLOSE;
    }
    // Without its last slash, as the saves' folders are named under it.
    savedata[length - 1] = '\0';
    // Read in paf's job, as the user waits for the page: how long it takes is logged.
    const uint64_t began = (uint64_t)sysGetSystemTime();
    save_batch *saves = local_saves_of(savedata);
    owns_log_value("user's saves read, ms",
                   (uint32_t)(((uint64_t)sysGetSystemTime() - began) / 1000));
    batch_flow *flow = start(view, BATCH_UPLOAD_SELECTED, saves);
    if (flow == NULL)
    {
        return MENU_END_CLOSE;
    }
    // The saves go to the cloud, which the user does not choose.
    flow->chosen = (destination){DESTINATION_CLOUD, 0, NULL};
    // Opened from no save's row, the selection starts on its first, focused again once the list
    // is up, as explore_plugin focuses its own dialogs' first row: its row's texts follow that.
    flow->start_row = 0;
    show_selection(flow);
    return MENU_END_PAGE_OPEN;
}

void batch_menu_selection_done(batch_flow *flow)
{
    list_page_show_panel(flow->view, 0);
    list_page_show_counts(flow->view, NULL);
    if (flow->kind == BATCH_DELETE_SELECTED || flow->kind == BATCH_UPLOAD_SELECTED)
    {
        // The system's question is over its selection page, whose list stays for O to return to;
        // the copy's is asked as the delete's.
        list_page_show_dialog(flow, 0);
        list_page_show_selected(flow);
        if (flow->kind == BATCH_DELETE_SELECTED)
        {
            ask(flow, &kDeleteQuestion, QUESTION_DELETE, on_delete_answer);
        }
        else
        {
            ask(flow, &kCopyQuestion, QUESTION_COPY, on_copy_answer);
        }
        return;
    }
    list_page_close_dialog(flow);
    show_destinations(flow);
}

void batch_menu_back(batch_flow *flow)
{
    list_page_close_dialog(flow);
    if (flow->step == BATCH_STEP_DESTINATION && flow->kind == BATCH_COPY_SELECTED)
    {
        show_selection(flow);
        return;
    }
    finish(flow, MENU_END_CLOSE);
}

void batch_menu_destination_chosen(batch_flow *flow)
{
    if (flow->kind == BATCH_COPY_SAVE &&
        copy_conflict_exists(&flow->chosen, &flow->saves->saves[0]))
    {
        // The system's refusal shows over its chooser, which stays, dimmed, for O to return to.
        list_page_dim_dialog(flow, 1);
        ask(flow, &kRefusal, QUESTION_NOTICE, on_refusal_read);
        return;
    }
    list_page_close_dialog(flow);
    if (flow->kind == BATCH_COPY_SAVE)
    {
        finish_copy(flow);
        return;
    }
    start_conflicts(flow);
}

void batch_menu_conflict_answered(batch_flow *flow, int overwrite, int apply_to_all)
{
    flow->conflict =
        copy_conflict_answer(&flow->chosen, flow->saves, flow->conflict, overwrite, apply_to_all);
    if (flow->conflict >= flow->saves->count)
    {
        finish_copy(flow);
    }
    else if (!conflict_page_show(flow))
    {
        finish(flow, MENU_END_CLOSE);
    }
}

void batch_menu_ask_cancel(batch_flow *flow)
{
    conflict_page_hide(flow);
    ask(flow, &kCancelQuestion, QUESTION_CANCEL, on_cancel_answer);
}
