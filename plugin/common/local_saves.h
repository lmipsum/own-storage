// SPDX-License-Identifier: GPL-3.0-or-later
// The logged-in user's saves on this PS3, for a copy of some of them to the cloud: the save folders
// of the user's savedata, as save_batch.h holds saves, each with its size as the Saved Data
// Utility counts it, its game's title and whether it cannot be copied; one is selectable once the
// system's list showed it (made_rows.h) or its database listed it (save_query.h). The rest of their
// texts are the system's own rows' (select_page.c): a save's date is set from its row once the list
// has made it, and a save here has no size text.

#ifndef OWNS_LOCAL_SAVES_H
#define OWNS_LOCAL_SAVES_H

#include <stddef.h>
#include <stdint.h>

#include "save_batch.h"

/**
 * The saves of a savedata folder in the folder's order, none selected and each unseen until the
 * selection list shows it: every folder of a name a save folder can have. A save cannot be copied,
 * and is locked, when its PARAM.SFO cannot be read as one (a broken save), when it has the
 * attribute that forbids copying it (CELL_SAVEDATA_ATTR_NODUPLICATE), and when it is the app's own
 * (OWNS_PROFILE_SAVE), which is never copied to the cloud.
 * @return NULL when the folder cannot be read or has no save
 */
save_batch *local_saves_of(const char *savedata);

/**
 * A file's share of a save's size as the Saved Data Utility shows it, whose row of a save counts
 * each file in whole kilobytes (measured: 2740 + 32768 + 13381 + 2048 bytes show as 51 KB).
 */
uint32_t local_saves_file_kilobytes(uint64_t bytes);

/**
 * Whether a PARAM.SFO's attributes forbid copying its save.
 * @return 0 as well when the bytes are no PARAM.SFO, or have no attributes
 */
int local_saves_sfo_locked(const uint8_t *sfo, size_t bytes);

// The room for a save's date, UTF-8 with its NUL: the system's form of one ("%c") takes about 20.
#define LOCAL_SAVES_DATE_BYTES 40

/**
 * Sets the date of a save of a batch local_saves_of() made, as the system's row shows it; a longer
 * one is cut.
 */
void local_saves_set_date(save_batch *batch, uint32_t save, const char *date);

// The most bytes of a PARAM.SFO's TITLE.
#define LOCAL_SAVES_TITLE_MAX 127

/**
 * A PARAM.SFO's TITLE, the game's title, UTF-8 as the PARAM.SFO has it, NUL-ended.
 * @param room the title's room; a longer title is cut
 * @return its bytes; 0, and the title empty, when the bytes have none
 */
size_t local_saves_sfo_title(const uint8_t *sfo, size_t bytes, char *title, size_t room);

#endif
