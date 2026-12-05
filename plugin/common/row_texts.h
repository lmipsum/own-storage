// SPDX-License-Identifier: GPL-3.0-or-later
// The focused row's save's sub-title and detail, which the selection page reads from the row index
// when a row has had the focus a second (row_info.h): the last save's are kept, so that the focus
// coming back to its row, as after the panel, the delete question or the chooser, reads nothing.
// No other save's texts are kept. A row of the system's database brings its save's texts itself,
// which are kept the same way (row_texts_keep).

#ifndef OWNS_ROW_TEXTS_H
#define OWNS_ROW_TEXTS_H

/** A save's texts, in one block on the VSH's heap with the save's name. */
typedef struct
{
    const char *name;
    const char *subtitle;
    const char *detail;
} row_texts;

/**
 * A save's texts: the kept ones when they are its, else read from the row index and kept in their
 * place.
 * @param kept the kept texts; NULL when none are; replaced by a read
 * @return NULL when the index has no such save, or the heap no room; the kept ones stay then
 */
const row_texts *row_texts_of(row_texts **kept, const char *name);

/**
 * Keeps a save's texts in place of the kept ones, so that row_texts_of() gives them.
 * @return 0 when the heap has no room; the kept ones stay then
 */
int row_texts_keep(row_texts **kept, const char *name, const char *subtitle, const char *detail);

/** Frees the kept texts; kept is NULL then. */
void row_texts_free(row_texts **kept);

#endif
