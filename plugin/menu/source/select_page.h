// SPDX-License-Identifier: GPL-3.0-or-later
// The selection page of Copy Multiple and Delete Multiple, as the Saved Data Utility has it: the
// saves of the list the user is on in the system's list dialog, where X ticks or clears a row's
// box, and right of it the panel of Select All, Clear All and OK with the count and size ticked;
// for a copy to the cloud the system's own rows of the user's saves. The flow's tick keeps the
// rows' boxes and the focused row's date and size (select_tick.h).

#ifndef OWNS_SELECT_PAGE_H
#define OWNS_SELECT_PAGE_H

#include "batch_flow.h"

/**
 * Opens the page on the list page: the selection list's view the flow names, its prompt by the
 * flow's kind, the panel and the counts.
 * @return 1 when the list opened
 */
int select_page_open(batch_flow *flow);

/**
 * Shows the page again after the delete question, its list as it was left, the list with the
 * input, as the system's page after O on its question (0x1e938).
 */
void select_page_resume(batch_flow *flow);

/** X on one of the panel's buttons. */
void select_page_push_button(batch_flow *flow, void *button);

/** Left or O on the panel: the list has the input again. */
void select_page_back_to_list(batch_flow *flow);

/**
 * Whether a row the selection list has made shows its box ticked.
 * @param item the row's PhXmItem
 * @return -1 when the row is none of the batch's saves or one that cannot be copied, and has no
 *     box to tick
 */
int select_page_row_selected(const batch_flow *flow, uint32_t row, const void *item);

/**
 * Notes the saves the system's database lists for a copy once its answer came (save_query.h); a
 * failed query is let go, and the saves the list has shown are taken as before.
 */
void select_page_note_query(batch_flow *flow);

/**
 * Lets the database's query go without waiting for its worker (save_query_end); a flow ends it
 * before it is freed.
 */
void select_page_end_query(batch_flow *flow);

/** Counts the user's saves out of the selection list's rows, as the system counts them. */
void select_page_note_rows(batch_flow *flow, const void *list);

/**
 * The rows of the selection list the list may have made: all of the batch's, or for the system's
 * rows of the user's saves those near the focus.
 * @param list the selection list; NULL gives none
 * @param first receives the first row
 * @param end receives the row after the last
 */
void select_page_rows_made(const batch_flow *flow, void *list, uint32_t *first, uint32_t *end);

#endif
