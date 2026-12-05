// SPDX-License-Identifier: GPL-3.0-or-later
// The app's XMB row the user is on, as the save menu's target (menu_target.h) names it.

#ifndef OWNS_FOCUSED_ROW_H
#define OWNS_FOCUSED_ROW_H

#include "menu_target.h"
#include "xmb_view.h"

/**
 * The app's index record of the focused row of a list: the one row of the item's title and
 * description, or, where several rows have those, the one of the key the list's file has at the
 * row's place; the list's file and the index are read once each.
 * @return on the VSH's heap (vsh_delete); NULL when none or still several match
 */
char *focused_row_find(const void *list, void *item);

/** Whether the list the user is on is one of the app's; no file is read. */
int focused_row_on_app_list(void);

/**
 * The target's parts for the XMB item the user is on.
 * @param place receives where the item's list is
 * @param shown receives the view that list shows
 * @return the row's record as the app's index has it, on the VSH's heap (vsh_delete); NULL when
 *         the item is none of the app's rows the index has
 */
char *focused_row_record(enum menu_place *place, xmb_view *shown);

/**
 * Whether the XMB is still on the target's row, where it was: explore_plugin may have opened
 * or closed a folder since the target was written.
 */
int focused_row_is_target(void);

#endif
