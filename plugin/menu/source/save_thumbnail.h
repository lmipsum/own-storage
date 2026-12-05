// SPDX-License-Identifier: GPL-3.0-or-later
// A save's thumbnail on the list page, as the Saved Data Utility shows one on its pages: the
// save's own icon when this PS3 has the save, else the system's image of a save; for more than one
// save, a stack of planes behind it.

#ifndef OWNS_SAVE_THUMBNAIL_H
#define OWNS_SAVE_THUMBNAIL_H

#include "batch_flow.h"
#include "save_batch.h"

/**
 * Shows a save's thumbnail, fading it in, or hides it. Its icon is a copy's destination's copy of
 * the save, else the logged-in user's; a save only in the cloud has the system's image. The flow
 * keeps the thumbnail and its memory until it is taken down.
 * @param save NULL hides the thumbnail
 */
void save_thumbnail_show(batch_flow *flow, const batch_save *save);

/**
 * Stacks planes behind the shown thumbnail, fading them in, as the system's thumbnail of more than
 * one save has them; save_thumbnail_show(NULL) takes them away.
 */
void save_thumbnail_show_stack(batch_flow *flow);

/** The heap a view decodes images on, the view's memory's +8 (its +0x14c); NULL when none. */
void *save_thumbnail_view_heap(int view);

/**
 * The pool the flow's images are made in, as ps3_savedata_plugin makes its icons and its rows' in
 * one pool of a megabyte (its "surf_sdu_delete_dialog"); made the first time.
 * @return NULL when there was no room for it
 */
void *save_thumbnail_pool(batch_flow *flow);

#endif
