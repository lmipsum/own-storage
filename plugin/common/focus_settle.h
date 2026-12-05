// SPDX-License-Identifier: GPL-3.0-or-later
// When the focus has stayed on one XMB row long enough for its info to show, as the system shows
// a save row's info panel only once the focus rests on the row (launcher row_panel.h).

#ifndef OWNS_FOCUS_SETTLE_H
#define OWNS_FOCUS_SETTLE_H

#include <stdint.h>

/**
 * Where the focus is: the list, its focused row's place and widget, and the list's row count; a
 * list that keeps its widget for another row, or gets rows, is another place.
 */
typedef struct
{
    const void *list;
    const void *item;
    int32_t index;
    int32_t rows;
} focus_place;

/** The place that had the focus at the last step, and since when. */
typedef struct
{
    focus_place place;
    uint64_t since;
    uint8_t settled;
} focus_settle;

/** What a step saw. */
enum focus_change
{
    /** Nothing new. */
    FOCUS_SAME,
    /** Another place, or none, has the focus since the last step. */
    FOCUS_MOVED,
    /** The place has had the focus long enough; once per place. */
    FOCUS_SETTLED,
};

/**
 * One look at the focus.
 * @param place where the focus is; an item of NULL when none counts
 * @param now the time, in microseconds
 * @param wait how long the focus rests before it settles, in microseconds
 */
enum focus_change focus_settle_step(focus_settle *focus, const focus_place *place, uint64_t now,
                                    uint64_t wait);

#endif
