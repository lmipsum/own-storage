// SPDX-License-Identifier: GPL-3.0-or-later
// A flow's tick: a paf timer on the list page that keeps the flow's pages up to date in paf's
// job, where their widgets are made and closed, as ps3_savedata_plugin keeps its pages with timers
// of their own (its conflict column: 0x120f4). Each tick gives the input back to the page a dialog
// answered over once that dialog is gone, and keeps the selection page and the conflict page.

#ifndef OWNS_BATCH_TICK_H
#define OWNS_BATCH_TICK_H

#include "batch_flow.h"

/**
 * Starts the flow's tick, which batch_flow_take_down stops.
 * The list page (OWNS_LIST_PAGE) must be open.
 */
void batch_tick_start(batch_flow *flow);

/** Notes the question's page with its dialog just opened, so the tick can tell when it is gone. */
void batch_tick_dialog_opened(batch_flow *flow);

#endif
