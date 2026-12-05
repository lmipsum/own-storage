// SPDX-License-Identifier: GPL-3.0-or-later
// A save's icon file decoded into a paf surface, as the Saved Data Utility decodes its
// thumbnails.

#ifndef OWNS_ICON_SURFACE_H
#define OWNS_ICON_SURFACE_H

/**
 * Decodes an image file, sized to a save icon's 320 x 176, into a surface of a pool.
 * @param heap the malloc_state paf decodes on
 * @return the surface with one reference counted (surface_release); NULL when it could not
 */
void *icon_surface_load(const char *path, void *heap, void *pool);

#endif
