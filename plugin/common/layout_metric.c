// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.88): its reader of the sizes is at 0x38c94 and its reader of the steps at
// 0x6006c (explore_code). Both readers load the table's address with "lis r9; lwz r11,
// table(r9)" at +0x8 and +0xc, and the last index with "lis r9; lwz r9, last(r9)" at +0x18 and
// +0x24 (ps3_savedata_plugin's 0x10a30 and 0x10a6c read the same two of paf's variables).
#include "layout_metric.h"

#include <stddef.h>

#include "explore_command.h"
#include "owns_log.h"
#include "vtable.h"

#define SIZES_READER_CODE_TRACED 0x38c94u
#define STEPS_READER_CODE_TRACED 0x6006cu
#define TABLE_HIGH_AT 0x8
#define TABLE_LOW_AT 0xc
#define LAST_HIGH_AT 0x18
#define LAST_LOW_AT 0x24
#define LIS_R9 0x3d200000u
#define LWZ_R11_R9 0x81690000u
#define LWZ_R9_R9 0x81290000u
#define LAYOUT_WORD_HALF 0xffffu
#define LAYOUT_WORD_HALF_BITS 16

int layout_metrics_find(layout_metrics *metrics, enum layout_table table)
{
    const uint32_t *reader =
        explore_code(table == LAYOUT_STEPS ? STEPS_READER_CODE_TRACED : SIZES_READER_CODE_TRACED);
    if (reader == NULL)
    {
        return 0;
    }
    const uint32_t values =
        explore_loaded_address(reader, TABLE_HIGH_AT, LIS_R9, TABLE_LOW_AT, LWZ_R11_R9);
    const uint32_t last =
        explore_loaded_address(reader, LAST_HIGH_AT, LIS_R9, LAST_LOW_AT, LWZ_R9_R9);
    if (values == 0 || last == 0)
    {
        owns_log("metric reader not as traced");
        return 0;
    }
    metrics->values = (const float *)(uintptr_t)object_word((const void *)(uintptr_t)values, 0);
    metrics->last = object_word((const void *)(uintptr_t)last, 0);
    return metrics->values != NULL;
}

float layout_metric(const layout_metrics *metrics, uint32_t id)
{
    return id <= metrics->last ? ((const volatile float *)metrics->values)[id] : 0.0f;
}

float layout_word(uint32_t word, float count)
{
    layout_metrics sizes;
    layout_metrics steps;
    if (!layout_metrics_find(&sizes, LAYOUT_SIZES) || !layout_metrics_find(&steps, LAYOUT_STEPS))
    {
        return 0.0f;
    }
    return layout_metric(&sizes, word & LAYOUT_WORD_HALF) +
           layout_metric(&steps, word >> LAYOUT_WORD_HALF_BITS) * count;
}
