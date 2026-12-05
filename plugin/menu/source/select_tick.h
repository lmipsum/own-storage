// SPDX-License-Identifier: GPL-3.0-or-later
// What the selection page (select_page.h) needs kept up on the flow's tick (batch_tick.h): the
// list dialog makes its rows' widgets anew as it scrolls, without the boxes the page gave them;
// its focused row's date and size are the save's own only once set from the row index, as a list
// file cannot hold them in the form the row reads; and the panel is laid out only once paf has
// measured its labels.

#ifndef OWNS_SELECT_TICK_H
#define OWNS_SELECT_TICK_H

#include "batch_flow.h"

/** Brings the flow's selection page's rows and panel up to date; nothing when it shows none. */
void select_tick(batch_flow *flow);

#endif
