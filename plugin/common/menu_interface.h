// SPDX-License-Identifier: GPL-3.0-or-later
// The save menu's view's own interface, which its module sets on the view as xmb_plugin sets its
// 'XMB2' (paf::View::SetInterface) and the launcher gets from the view by its id
// (plugin_GetInterface), as explore_plugin's and xmb_plugin's are got: what the launcher has the
// view open for a row other than through its option menu.

#ifndef OWNS_MENU_INTERFACE_H
#define OWNS_MENU_INTERFACE_H

// The interface's id: "OWNS".
#define MENU_INTERFACE_ID 0x4f574e53

/** The interface's entries. */
enum menu_interface_entry
{
    /**
     * X on the row that copies the user's saves to the cloud (menu_interface_open): the selection
     * of the user's saves opens, and the menu ends itself.
     */
    MENU_INTERFACE_OPEN_UPLOAD,
    MENU_INTERFACE_ENTRIES
};

/**
 * An entry that opens a page for the view, in paf's job, once the launcher has saved the XMB's
 * state.
 * @return 1 once the view took it over
 */
typedef int (*menu_interface_open)(int view);

#endif
