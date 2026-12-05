// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's action for the app's row of the saves in the cloud, as the Saved Data Utility's
// options for its Online Storage row: Information alone.

#ifndef OWNS_CLOUD_MENU_H
#define OWNS_CLOUD_MENU_H

#include "menu_finish.h"
#include "menu_rows.h"
#include "menu_target.h"

/**
 * Runs the row's action, the option menu closed already: Information shows the storage's free
 * space, as the row's description has it.
 * @param target the row's, a ROW_RECORD_CLOUD record
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end cloud_menu_run(int view, enum menu_action action, const menu_target *target);

#endif
