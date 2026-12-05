// SPDX-License-Identifier: GPL-3.0-or-later
// The full-screen page behind a batch's pages, a copy of the Saved Data Utility's selection page
// (ps3_savedata_plugin's page_plugin_selection): the prompt above the system's list dialog, the
// button panel and the count and size of the saves ticked beside it, and one save's thumbnail and
// texts for the conflict page and the delete question. The frame's lines around the list dialog are
// an empty dialog of their own, as that page has them.

#ifndef OWNS_LIST_PAGE_H
#define OWNS_LIST_PAGE_H

#include "batch_flow.h"

// The button panel's buttons, as owns_menu.json names them after ps3_savedata_plugin's.
#define LIST_PAGE_SELECT_ALL "cmdbtn_select_all"
#define LIST_PAGE_CLEAR_ALL "cmdbtn_deselect_all"
#define LIST_PAGE_OK "cmdbtn_decide_src"

/** Opens the page with the Saved Data Utility's looks behind it, nothing on it yet. */
void list_page_open(int view);

/** What a list dialog of the page calls; NULL where nothing is done. */
typedef struct
{
    list_dialog_key push;
    list_dialog_key back;
    list_dialog_key right;
    /** A row gets or loses the focus. */
    list_dialog_row_focus row_focus_in;
    list_dialog_row_focus row_focus_out;
    /** A row's widget is made, which the callback then builds, or goes (list_dialog.h). */
    list_dialog_row_focus row_made;
    list_dialog_row_gone row_gone;
} list_page_dialog_keys;

/**
 * Opens one of the system's list dialogs on the page, of the flow's address, the frame's lines
 * around it and the prompt above it. Its callbacks get the flow as their user word.
 * @param name BATCH_SELECT_DIALOG or BATCH_DESTINATION_DIALOG
 * @param style its rows' layout, as the system's dialog of the same rows has it
 * @param prompt UTF-16, NUL-ended
 * @param keys its callbacks, which the dialog keeps a copy of
 * @return 1 when it opened
 */
int list_page_open_dialog(batch_flow *flow, const char *name, enum list_dialog_style style,
                          const unsigned short *prompt, const list_page_dialog_keys *keys);

/** Closes the open list dialog and its frame; nothing happens when none is open. */
void list_page_close_dialog(batch_flow *flow);

/** The open list dialog's list; NULL when none is open. */
void *list_page_dialog_list(const batch_flow *flow);

/** Dims the prompt and the open list dialog under a message over them, or brings them back. */
void list_page_dim_dialog(const batch_flow *flow, int dimmed);

/**
 * Hides the prompt and the open list dialog, which stays open, and the frame's lines, for a
 * dialog of their own; or shows them again.
 */
void list_page_show_dialog(batch_flow *flow, int shown);

/** Shows the button panel, its labels and looks the system's, or hides it. */
void list_page_show_panel(int view, int shown);

/**
 * Shows how many of a batch's saves are ticked and their size, as the selection page does, and OK
 * greyed while none is; NULL takes the counts away.
 */
void list_page_show_counts(int view, const save_batch *saves);

/** Shows one save's thumbnail and texts, as the conflict page has them; NULL takes them away. */
void list_page_show_save(batch_flow *flow, const batch_save *save);

/**
 * Shows the ticked saves as the system's delete question has them: one as list_page_show_save
 * does; more by the first one's thumbnail with a stack behind it, their count and their size.
 * list_page_show_save(NULL) takes them away.
 */
void list_page_show_selected(batch_flow *flow);

#endif
