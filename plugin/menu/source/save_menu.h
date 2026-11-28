// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's actions for one of the app's save rows.

#ifndef OWNS_SAVE_MENU_H
#define OWNS_SAVE_MENU_H

#include "menu_finish.h"
#include "menu_rows.h"
#include "menu_target.h"

/**
 * Runs a save's action, the option menu closed already: Copy chooses where the save goes, then has
 * the app copy it; Delete asks first, then has the app delete the save in the cloud; Information
 * shows the save's information page; Delete Multiple and Copy Multiple choose the saves of the
 * row's list first (batch_menu.h).
 * @param target the save's, a ROW_RECORD_SAVE record
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end save_menu_run(int view, enum menu_action action, const menu_target *target);

#endif
