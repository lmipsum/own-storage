// SPDX-License-Identifier: GPL-3.0-or-later
// paf's surfaces, the images its widgets draw: counted references, and the pools of graphics
// memory they are made in.

#ifndef OWNS_PAF_SURFACE_H
#define OWNS_PAF_SURFACE_H

#include <stdint.h>

/** A pool surfaces are made in, and the graphics memory it holds; both NULL when there is none. */
typedef struct
{
    void *area;
    void *pool;
} surface_pool;

/**
 * Makes a pool over an area of graphics memory of a size.
 * @return 0 when there was no room, and the pool stays empty
 */
int surface_pool_create(surface_pool *pool, uint32_t bytes, const char *name);

/** Frees a pool and its memory, which no surface may use any more; an empty pool stays so. */
void surface_pool_free(surface_pool *pool);

/** Counts a reference to a surface more. */
void surface_retain(void *surface);

/** Counts a reference to a surface less: the last deletes it. NULL is none. */
void surface_release(void *surface);

#endif
