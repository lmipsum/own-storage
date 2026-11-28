// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin's XMB lists: one PhXmList per opened folder level, on its list page.

#ifndef OWNS_XMB_LIST_H
#define OWNS_XMB_LIST_H

#include <stdint.h>

// explore_plugin's page of the XMB's lists.
#define XMB_LIST_PAGE "expage_explore_list"

// The most lists xmb_lists finds: more levels than the XMB opens.
#define XMB_LISTS_MAX 8

/**
 * explore_plugin's PhXmLists on its list page, depth first.
 * @return how many were stored in lists; 0 when explore_plugin shows none
 */
int xmb_lists(void **lists, int room);

/** The PhXmList of the level the user is on; NULL when explore_plugin shows none. */
void *xmb_focused_list(void);

/** A list by its address, if it is still one of explore_plugin's PhXmLists; else NULL. */
void *xmb_list_if_open(uint32_t address);

/** How many items a PhXmList has, as it is now. */
int32_t xmb_list_item_count(const void *list);

/**
 * The item a PhXmList has its cursor on. explore_plugin may change the list meanwhile, so the
 * index may be past its items.
 */
int32_t xmb_list_focused_index(const void *list);

/** The widget of one of a PhXmList's items; NULL for an index that is none of its items'. */
void *xmb_list_item(void *list, int32_t index);

#endif
