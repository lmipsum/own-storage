// SPDX-License-Identifier: GPL-3.0-or-later
#include "made_rows.h"

#include <stddef.h>

uint32_t made_rows_save(const made_rows *made, const save_batch *saves, const void *item)
{
    for (uint32_t i = 0; item != NULL && i < MADE_ROWS_MAX; ++i)
    {
        if (made->rows[i].item == item)
        {
            return made->rows[i].save;
        }
    }
    return saves->count;
}

void made_rows_forget(made_rows *made, const void *item)
{
    for (uint32_t i = 0; item != NULL && i < MADE_ROWS_MAX; ++i)
    {
        if (made->rows[i].item == item)
        {
            made->rows[i].item = NULL;
        }
    }
}

batch_save *made_rows_note(made_rows *made, save_batch *saves, void *item, uint32_t save)
{
    made_rows_forget(made, item);
    if (item == NULL || save >= saves->count)
    {
        return NULL;
    }
    batch_save *noted = &saves->saves[save];
    for (uint32_t i = 0; i < MADE_ROWS_MAX; ++i)
    {
        if (made->rows[i].item == NULL)
        {
            made->rows[i] = (made_row){item, save};
            noted->unseen = 0;
            return noted;
        }
    }
    noted->selected = 0;
    noted->unseen = 1;
    return NULL;
}

int made_rows_note_list(save_batch *saves, int32_t rows)
{
    const uint32_t listed = rows > 0 ? (uint32_t)rows : 0;
    const int changed = listed != saves->listed;
    saves->listed = listed;
    return changed;
}
