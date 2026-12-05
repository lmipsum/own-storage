// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) gives a copy to another user conflict type 1, the refusal
// (0x12394), whether or not the save is that user's or copy-protected, as it does when run.
#include "copy_conflict.h"

#include "destination.h"

int copy_conflict_exists(const destination *where, const batch_save *save)
{
    return destination_has_save(where, save->name);
}

uint32_t copy_conflict_next(const destination *where, const save_batch *saves, uint32_t from)
{
    uint32_t at = from;
    while (at < saves->count &&
           !(saves->saves[at].selected && copy_conflict_exists(where, &saves->saves[at])))
    {
        ++at;
    }
    return at;
}

uint32_t copy_conflict_count(const destination *where, const save_batch *saves)
{
    uint32_t count = 0;
    for (uint32_t at = copy_conflict_next(where, saves, 0); at < saves->count;
         at = copy_conflict_next(where, saves, at + 1))
    {
        ++count;
    }
    return count;
}

int copy_conflict_is_last(const save_batch *saves, uint32_t at)
{
    for (uint32_t next = at + 1; next < saves->count; ++next)
    {
        if (saves->saves[next].selected)
        {
            return 0;
        }
    }
    return 1;
}

uint32_t copy_conflict_answer(const destination *where, save_batch *saves, uint32_t at,
                              int overwrite, int apply_to_all)
{
    // Apply to All answers every save the page would show next too.
    do
    {
        saves->saves[at].selected = overwrite != 0;
        saves->saves[at].overwrite = overwrite != 0;
        at = copy_conflict_next(where, saves, at + 1);
    } while (apply_to_all && at < saves->count);
    return at;
}
