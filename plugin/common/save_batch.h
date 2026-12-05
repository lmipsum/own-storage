// SPDX-License-Identifier: GPL-3.0-or-later
// The saves in the cloud one of the save menu's actions is for: the row's save, every save of the
// row's game, or the saves the user ticks on the selection page; never one of a name no save
// folder can have (save_folder_name.h). Their texts are the app's row index's (row_record.h),
// copied for only the batch's saves and only those its pages show for every save; a save's
// sub-title and detail, up to 1 KB, are read when its row is focused (save_batch_read_texts). A
// batch lives on the VSH's heap, as the modules write no globals, in one block with its saves and
// their texts. The logged-in user's own saves, for a copy to the cloud, are a batch too
// (local_saves.h).

#ifndef OWNS_SAVE_BATCH_H
#define OWNS_SAVE_BATCH_H

#include <stddef.h>
#include <stdint.h>

#include "owns_paths.h"
#include "save_folder_name.h"

/** A save of a batch; its texts are in the batch's block. */
typedef struct
{
    /** The save folder's name. */
    const char *name;
    const char *title;
    /** When the save was stored, and its size, as the XMB shows them. */
    const char *updated;
    const char *size;
    /** The size in KB, which the selection page sums. */
    uint32_t kilobytes;
    /** Whether the action is for this save. */
    uint8_t selected;
    /** Whether the save cannot be copied (local_saves.h), so that it is never selected. */
    uint8_t locked;
    /**
     * Whether neither the selection list showed the save yet (made_rows.h) nor the system's
     * database listed it (save_query.h), so that it is not selected either: the list may leave out
     * a save of the folder.
     */
    uint8_t unseen;
    /** Whether the user chose on its conflict page to replace the destination's save. */
    uint8_t overwrite;
    /** Whether the system's database has the save among those a copy may take (save_query.h). */
    uint8_t queried;
} batch_save;

/** A batch: the saves in the order their list shows them, then their texts. */
typedef struct
{
    uint32_t count;
    /** The rows its selection list has, which it is counted out of; 0 for its own count. */
    uint32_t listed;
    /** Whether the system's database told which saves a copy may take (save_batch_note_query). */
    uint32_t query_known;
    batch_save saves[];
} save_batch;

/**
 * A save the system's database lists for a copy: its folder's name, its size in KB when the
 * database has one, and its place in the batch (save_batch_place_query).
 */
typedef struct
{
    char name[SAVE_FOLDER_NAME_MAX + 1];
    uint32_t kilobytes;
    uint8_t sized;
    uint32_t at;
} queried_save;

/** The one save of a name, selected; NULL when the row index has none of it. */
save_batch *save_batch_of_save(const char *name);

/** Every save of a game, selected; NULL when the row index has none. */
save_batch *save_batch_of_game(const char *game_id);

/**
 * Every save in the cloud, as the row index lists them, read once for a flow that asks of many
 * whether the cloud has a save of their names (destination.h).
 * @return a batch without saves when the row index has none; NULL when it could not be read
 *     whole, so that no copy goes on without knowing what the cloud has
 */
save_batch *save_batch_of_cloud(void);

// The longest view of the saves to choose from, with its NUL: the stem, the sort's letter, and for
// a game's the separator and the game's ID, which a save folder's name starts with.
#define SAVE_BATCH_VIEW_BYTES                                                                      \
    (sizeof OWNS_SELECT_VIEW_STEM - 1 + 1 + sizeof OWNS_SELECT_GAME_SEPARATOR - 1 +                \
     SAVE_FOLDER_NAME_MAX + 1)
// The longest view's file, with its NUL (save_batch_view_file).
#define SAVE_BATCH_VIEW_FILE_BYTES                                                                 \
    (sizeof OWNS_LIST_DIR - 1 + SAVE_BATCH_VIEW_BYTES - 1 + sizeof OWNS_LIST_SUFFIX - 1 + 1)

/**
 * The view of the saves to choose from in a sort, as the app's XmbSelectView names it: of all
 * saves, or of a game's.
 * @param game_id the game's ID; NULL for all saves
 * @return the view's length; 0 when the ID is no start of a save folder's name, or the view does
 *         not fit
 */
size_t save_batch_view_id(char sort, const char *game_id, char *view_id, size_t room);

/**
 * The file of a view of the saves to choose from, which holds that view alone.
 * @return the path's length; 0 when it does not fit
 */
size_t save_batch_view_file(const char *view_id, char *path, size_t room);

/**
 * The saves a view of the saves to choose from lists, in its order, none selected.
 * @return NULL when there is no such view, it is empty, or the row index does not have every save
 *         of it
 */
save_batch *save_batch_of_view(const char *view_id);

/** Takes a save's own sub-title and detail, as its PARAM.SFO has them, unescaped. */
typedef void (*save_texts_handler)(const char *subtitle, const char *detail, void *data);

/**
 * Reads a save's sub-title and detail from the row index and hands them over; the texts last only
 * as long as the call.
 * @return 1 when the index has the save
 */
int save_batch_read_texts(const char *name, save_texts_handler handler, void *data);

/**
 * Finds the places of the saves the system's database lists for a copy among the batch's saves,
 * by their names. A name the batch has not gets the batch's count.
 */
void save_batch_place_query(const save_batch *batch, queried_save *saves, uint32_t count);

/**
 * Notes the saves the system's database lists for a copy, once placed: each of the batch's saves
 * among them may be selected at once, with the size the database has of it, when it has one; one
 * the batch has not is left out, so that nothing but the user's own save folders is ever taken.
 */
void save_batch_note_query(save_batch *batch, const queried_save *saves, uint32_t count);

/** Frees a batch with its texts. */
void save_batch_free(save_batch *batch);

/**
 * Selects the saves of a batch a copy may take, or none: once the system's database told them
 * (save_batch_note_query), those it lists, as the Saved Data Utility's Select All takes them; until
 * then, those the selection list has shown. A locked save is never selected.
 */
void save_batch_select_all(save_batch *batch, int selected);

/**
 * How many of a batch's saves are selected.
 * @param kilobytes set to their sizes' sum
 */
uint32_t save_batch_selected(const save_batch *batch, uint32_t *kilobytes);

/** The first selected save in the batch's order; NULL when none is. */
const batch_save *save_batch_first_selected(const save_batch *batch);

/** Where a save of a name is in the batch's order; the batch's count when it has none of it. */
uint32_t save_batch_index(const save_batch *batch, const char *name);

#endif
