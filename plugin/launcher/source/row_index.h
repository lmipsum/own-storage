// SPDX-License-Identifier: GPL-3.0-or-later
// Which of the app's XMB rows an item is, by the app's row index (OWNS_ROWS_FILE, row_record.h):
// the row whose title and description are the item's, and whose key is the item's row's where
// several rows have those.

#ifndef OWNS_ROW_INDEX_H
#define OWNS_ROW_INDEX_H

/**
 * The record of the one game or save row with this title and description, in one pass over the
 * index: the one row of those texts, or where several have them, the one of these of the key.
 * @param title the item's title, UTF-8
 * @param info the item's description, UTF-8
 * @param key the row's key; NULL when not known
 * @return a copy of the record as the index has it, NUL-ended, on the VSH's heap (vsh_delete);
 *         NULL when no row, or several and not one of them of the key, match, or the index
 *         cannot be read
 */
char *row_index_find(const char *title, const char *info, const char *key);

#endif
