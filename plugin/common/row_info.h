// SPDX-License-Identifier: GPL-3.0-or-later
// The selection page's texts of the focused row's save, as ps3_savedata_plugin (4.82/4.88) shows
// its text_select_subtitle, text_select_detail and text_select_detail_omit: emptied as a row gets
// the focus, faded in once the detail is still, filled a second later, the sub-title scrolled
// when wider than its box while the list has the input and "..." after a detail its box cuts
// short; faded out as the row loses the focus or the list is hidden. Their state is the flow's.

#ifndef OWNS_ROW_INFO_H
#define OWNS_ROW_INFO_H

#include <stdint.h>

#include "batch_flow.h"

/**
 * A row got the focus (the system's 0x21ab8): the texts are emptied, fade in, and show the row's
 * save's detail and sub-title a second later.
 * @param row the save's place in the flow's batch
 */
void row_info_focus_in(batch_flow *flow, int32_t row);

/** The row lost the focus (0x21930): its texts wait no longer and fade out. */
void row_info_focus_out(batch_flow *flow);

/**
 * Fades the texts in once the detail is still, scrolling the sub-title again, or out, its scroll
 * stopped, as the list is shown or hidden (0x23288).
 */
void row_info_show(batch_flow *flow, int shown);

/**
 * The list gets the input back, or the panel takes it, as flow->in_panel says: the sub-title
 * scrolls, or stands (0x23388).
 */
void row_info_list_focus(const batch_flow *flow);

/**
 * The page closes or the flow is taken down (0x231ec): no timer waits, the scroll is gone, and
 * the texts are clear.
 */
void row_info_close(batch_flow *flow);

#endif
