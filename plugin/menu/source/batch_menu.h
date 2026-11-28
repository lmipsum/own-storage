// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's copies and deletes of several saves, and the copy of the logged-in user's saves
// to the cloud, from the first of their full-screen pages to the action left for the app: which
// page follows which, as in the Saved Data Utility. The pages tell it what the user did; it runs
// in paf's job.

#ifndef OWNS_BATCH_MENU_H
#define OWNS_BATCH_MENU_H

#include "batch_flow.h"
#include "menu_finish.h"
#include "menu_target.h"

/**
 * Copy on a save's row: the destination chooser, then the copy, or the system's refusal when the
 * destination has the save already.
 * @return MENU_END_PAGE_OPEN once a page shows, which ends the menu itself
 */
enum menu_end batch_menu_copy_save(int view, const menu_target *target);

/**
 * Copy on a game's row: the destination chooser for all the game's saves, then the conflict page
 * for each save the destination has already, then the copy of the others.
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_copy_game(int view, const menu_target *target);

/**
 * Copy Multiple or Delete Multiple on a save's row: the selection page of the saves of the row's
 * list, then the copy's pages as for a game's, or the system's delete question.
 * @param kind BATCH_COPY_SELECTED or BATCH_DELETE_SELECTED
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_select(int view, enum batch_kind kind, const menu_target *target);

/**
 * X on the row that copies the user's saves to the cloud: the selection page of the user's saves
 * on this PS3, then the system's question whether to copy them, then the conflict page for each
 * save the cloud has already.
 * @return as batch_menu_copy_save
 */
enum menu_end batch_menu_upload(int view);

/** OK on the selection page, with saves ticked. */
void batch_menu_selection_done(batch_flow *flow);

/**
 * O on the selection page, its list or its panel, or on the chooser: the selection, or the chooser
 * of a copy without one, ends the flow.
 */
void batch_menu_back(batch_flow *flow);

/** X on a destination: flow->chosen is set. */
void batch_menu_destination_chosen(batch_flow *flow);

/**
 * The conflict page's answer for the save it showed, or for all saves it would show: overwritten,
 * or left out.
 */
void batch_menu_conflict_answered(batch_flow *flow, int overwrite, int apply_to_all);

/** O on the conflict page: the system's question whether to cancel the copy. */
void batch_menu_ask_cancel(batch_flow *flow);

#endif
