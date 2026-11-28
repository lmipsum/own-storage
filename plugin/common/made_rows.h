// SPDX-License-Identifier: GPL-3.0-or-later
// Which save each row of the user's saves on the selection page is (BATCH_UPLOAD_SELECTED): the
// system's list makes rows only near its focus, and a row tells its save by its data only as it is
// made, so the rows made are noted by their PhXmItem. A save is selectable once its row was made
// (save_batch.h: unseen), or once the system's database listed it for a copy (save_query.h): the
// list need not show every save folder the batch has, and as many rows as saves are not the same
// saves.

#ifndef OWNS_MADE_ROWS_H
#define OWNS_MADE_ROWS_H

#include <stdint.h>

#include "save_batch.h"

// The rows the list has made at once, near its focus: it shows 8 at most.
#define MADE_ROWS_MAX 64

/** A row the list has made, and its save's place in the batch. */
typedef struct
{
    void *item;
    uint32_t save;
} made_row;

/** The rows made; a row of no item is a free place. */
typedef struct
{
    made_row rows[MADE_ROWS_MAX];
} made_rows;

/**
 * The save of a row made, by its PhXmItem.
 * @return its place in the batch; the batch's count when the row is none of its saves
 */
uint32_t made_rows_save(const made_rows *made, const save_batch *saves, const void *item);

/**
 * Notes the save of a row made; the save is listed then. Without room for the row, the save is
 * left unlisted and unselected, so that no row shows a box that X does not tick, nor a save goes
 * that the user cannot see.
 * @param save its place in the batch; the batch's count for a row of none of its saves
 * @return the save; NULL when the row is none of the batch's, or not noted
 */
batch_save *made_rows_note(made_rows *made, save_batch *saves, void *item, uint32_t save);

/** Forgets a row the list let go of. */
void made_rows_forget(made_rows *made, const void *item);

/**
 * Notes how many rows the list has, which the selection page counts its saves out of.
 * @return whether that changed
 */
int made_rows_note_list(save_batch *saves, int32_t rows);

#endif
