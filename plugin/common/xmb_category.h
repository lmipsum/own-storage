// SPDX-License-Identifier: GPL-3.0-or-later
// The XMB's category, as explore_plugin keeps which one has the input.

#ifndef OWNS_XMB_CATEGORY_H
#define OWNS_XMB_CATEGORY_H

/**
 * Gives explore_plugin's focus back to the category the XMB's bar shows, with the call xmb_plugin
 * focuses a category with. explore_plugin's list dialog takes that focus for a category of its
 * own, which keeps it once the dialog is closed: the XMB's lists would then not take the input.
 */
void xmb_category_refocus(void);

#endif
