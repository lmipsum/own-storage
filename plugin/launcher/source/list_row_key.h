// SPDX-License-Identifier: GPL-3.0-or-later
// The key of an app list's row by its place in the list, from the list file the app wrote: one
// element a line, a view's rows in its Items in the order the XMB shows them.

#ifndef OWNS_LIST_ROW_KEY_H
#define OWNS_LIST_ROW_KEY_H

#include <stddef.h>
#include <stdint.h>

// Room for a row's key and its NUL; the app's keys are far shorter.
#define LIST_ROW_KEY_BYTES 64

/**
 * The key of the row at a place of a list, as explore_plugin's query URL names the list:
 * "xmb://localhost<file>#<view>", or "...#<view>.<key>" for a folder opened from a row of that
 * view, whose own source the row's src names.
 * @param position the row's place, from 0
 * @param key receives it, NUL-ended; LIST_ROW_KEY_BYTES
 * @return 1 when found
 */
int list_row_key(const char *url, int32_t position, char *key);

/**
 * How many rows a list has, as list_row_key names it.
 * @return -1 when its file does not tell
 */
int32_t list_row_count(const char *url);

#endif
