// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's actions for one of the app's game folder rows, which take all of the game's
// saves in the cloud at once.

#ifndef OWNS_GAME_MENU_H
#define OWNS_GAME_MENU_H

#include "menu_finish.h"
#include "menu_rows.h"
#include "menu_target.h"

/**
 * Runs a game folder's action, the option menu closed already: Copy chooses where the game's
 * saves go, then has the app copy them (batch_menu.h); Delete asks first, then has the app delete
 * them in the cloud; Information shows the folder's information page.
 * @param target the folder's, a ROW_RECORD_GAME record
 * @return how the menu ends; MENU_END_PAGE_OPEN while a page shows
 */
enum menu_end game_menu_run(int view, enum menu_action action, const menu_target *target);

#endif
