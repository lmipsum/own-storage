// SPDX-License-Identifier: GPL-3.0-or-later
// Triangle on one of the app's save or game folder rows opens the save menu for that row; X on the
// row that copies the user's saves to the cloud opens the save menu's view on their selection.

#ifndef OWNS_ITEM_MENU_H
#define OWNS_ITEM_MENU_H

/**
 * Opens the save menu for the XMB item the user is on, when it is one of the app's rows with an
 * options menu; on any other item, or with the menu open already, nothing happens.
 */
void item_menu_open_for_focused_item(void);

/**
 * Opens the save menu's view on the selection of the user's saves, when the XMB item the user is
 * on is the row that copies them to the cloud; on any other item, or with the menu open already,
 * nothing happens.
 */
void item_menu_open_for_upload_row(void);

#endif
