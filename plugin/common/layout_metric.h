// SPDX-License-Identifier: GPL-3.0-or-later
// The system's layout metrics: the sizes the XMB's plugins lay their pages out by, in two tables
// explore_plugin reads with functions of its own, which is how they are found here. A layout word,
// as the system's RCOs and plugins write them, names a size in its lower half and a step in its
// upper half, the step counting as many times as its offset says.

#ifndef OWNS_LAYOUT_METRIC_H
#define OWNS_LAYOUT_METRIC_H

#include <stdint.h>

/** The system's two tables. */
enum layout_table
{
    /** The sizes, by a layout word's lower half (paf's table at its variable 0x87fe33b0). */
    LAYOUT_SIZES,
    /** The steps, by a layout word's upper half (paf's table at its variable 0xa7276ccc). */
    LAYOUT_STEPS,
};

/** One of the tables. */
typedef struct
{
    const float *values;
    uint32_t last;
} layout_metrics;

/**
 * Finds a table through explore_plugin's reader of it; nothing is read unless the reader's code is
 * the traced one.
 * @return 1 when found
 */
int layout_metrics_find(layout_metrics *metrics, enum layout_table table);

/** A metric's value; 0 past the table's last. */
float layout_metric(const layout_metrics *metrics, uint32_t id);

/**
 * A layout word's value, as ps3_savedata_plugin works one out (its 0x10aa8): the size its lower
 * half names, plus the step its upper half names as many times as count says.
 * @return 0 when the tables are not found
 */
float layout_word(uint32_t word, float count);

#endif
