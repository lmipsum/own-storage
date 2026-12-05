// SPDX-License-Identifier: GPL-3.0-or-later
// What the conflict page (conflict_page.h) needs done on the flow's tick (batch_tick.h): its
// button column is placed by its labels' widths, which paf measures only after the page shows.

#ifndef OWNS_CONFLICT_TICK_H
#define OWNS_CONFLICT_TICK_H

#include "batch_flow.h"

/** Places the flow's conflict page's button column once it can; nothing when it shows none. */
void conflict_tick(batch_flow *flow);

#endif
