// SPDX-License-Identifier: GPL-3.0-or-later
// A field's bytes as the system's database gives them (save_query.c): its bytes and their count,
// a text with or without its NUL, a number big-endian.

#ifndef OWNS_DB_FIELD_H
#define OWNS_DB_FIELD_H

#include <stddef.h>
#include <stdint.h>

/** Whether a field's bytes are a text: its bytes, then nothing but NULs. */
int db_field_is(const uint8_t *bytes, uint32_t length, const char *text);

/**
 * A save folder's name a field's bytes hold: up to a NUL or their end, nothing but NULs after
 * it, and a name a save folder can have (save_folder_name.h).
 * @param name receives it, SAVE_FOLDER_NAME_MAX bytes and its NUL; empty when it is none
 * @return its length; 0 when the bytes are none, too long, or not a save folder's name
 */
size_t db_field_name(const uint8_t *bytes, uint32_t length, char *name);

// The bytes of a size (Common.size).
#define DB_FIELD_SIZE_BYTES 8

/**
 * A size in KB a field's bytes hold, as the system's rows have Common.size: 8 bytes, big-endian,
 * whose high word is 0.
 * @return 0 when the bytes are none of that, and the size is left as it was
 */
int db_field_kilobytes(const uint8_t *bytes, uint32_t length, uint32_t *kilobytes);

#endif
