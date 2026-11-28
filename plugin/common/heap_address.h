// SPDX-License-Identifier: GPL-3.0-or-later
// An object's address on the VSH's heap, kept in a file for the other plugin module or a later
// round: a mark, so that no other text passes for one, then the address as hex. An address read
// back is taken only when it is an aligned one on the VSH's heap with room for the object.

#ifndef OWNS_HEAP_ADDRESS_H
#define OWNS_HEAP_ADDRESS_H

#include <stddef.h>
#include <stdint.h>

/** Whether bytes of a size from an address are all on the VSH's heap. */
int heap_range_valid(uint32_t address, uint32_t size);

/** Whether an object of a size can start at an address: aligned, and on the VSH's heap. */
int heap_address_valid(uint32_t address, uint32_t size);

/**
 * Writes an address, marked, to a file, which then holds only that.
 * @return 1 when written whole
 */
int heap_address_write(const char *path, const void *address);

/**
 * The address a file holds, as heap_address_write wrote it.
 * @param size the object's bytes, which must fit on the heap from there
 * @return NULL when the file is missing, not as written, or the address is not a valid one
 */
void *heap_address_read(const char *path, uint32_t size);

/**
 * Appends an address's hex digits, without the mark, as a file's name can carry it.
 * @return the text's new length
 */
size_t heap_address_put_hex(char *text, size_t length, size_t room, const void *address);

#endif
