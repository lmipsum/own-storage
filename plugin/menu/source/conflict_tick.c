// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) places its conflict page's button column each time the page
// shows a save: a 20 ms timer on the column (0x120f4) runs 0x17e3c, which waits until every shown
// button's label is laid out and then moves the column to its RCO's x (layout word 0xac) less half
// the widest label (vtable +0x58: 0xac, 0, 0 and the vec4 {-widest / 2, 0, 0}). Without it the
// column stands half its width too far right.
#include "conflict_tick.h"

#include <stddef.h>

#include "batch_flow.h"
#include "paf.h"
#include "widget_look.h"

#define COLUMN_PLANE "plane_cnf_cmdbtn"
#define COLUMN_X 0xac

// The column's buttons, shown or not.
static const char *const kButtons[] = {"cmdbtn_overwrite", "cmdbtn_nosave", "cmdbtn_chk_applyall"};
#define BUTTONS (sizeof kButtons / sizeof kButtons[0])

/**
 * Places the column as ps3_savedata_plugin does.
 * @return 0 while its labels are not laid out yet; 1 once done, or when it cannot be
 */
static int place_column(int view)
{
    void *column = View_FindWidget(view, COLUMN_PLANE);
    if (column == NULL)
    {
        return 1;
    }
    void *buttons[BUTTONS];
    for (size_t i = 0; i < BUTTONS; ++i)
    {
        buttons[i] = View_FindWidget(view, kButtons[i]);
        if (buttons[i] == NULL)
        {
            return 1;
        }
    }
    const float widest = widget_widest_label(buttons, BUTTONS);
    if (widest <= 0.0f)
    {
        return 0;
    }
    widget_set_layout_position(column, COLUMN_X, 0, 0, -0.5f * widest, 0.0f);
    return 1;
}

void conflict_tick(batch_flow *flow)
{
    if (flow->step == BATCH_STEP_CONFLICT && !flow->column_placed)
    {
        flow->column_placed = (uint8_t)place_column(flow->view);
    }
}
