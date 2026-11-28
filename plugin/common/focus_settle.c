// SPDX-License-Identifier: GPL-3.0-or-later
#include "focus_settle.h"

#include <stddef.h>

/** Whether two places are the same row of the same list. */
static int same_place(const focus_place *a, const focus_place *b)
{
    return a->list == b->list && a->item == b->item && a->index == b->index && a->rows == b->rows;
}

enum focus_change focus_settle_step(focus_settle *focus, const focus_place *place, uint64_t now,
                                    uint64_t wait)
{
    if (!same_place(&focus->place, place))
    {
        focus->place = *place;
        focus->since = now;
        focus->settled = 0;
        return FOCUS_MOVED;
    }
    if (place->item == NULL || focus->settled || now - focus->since < wait)
    {
        return FOCUS_SAME;
    }
    focus->settled = 1;
    return FOCUS_SETTLED;
}
