// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) reads a row's attribute (its 0x51664, 0x516fc, 0x51768): the
// row's data asked for its interface 0x04cba4b668384878 (its vtable +0x20, into a 16-byte aligned
// word), whose vtable +8 takes the key and 0 and gives the value's bytes, NULL when the row has
// none; a text's bytes are the text, a number's its bytes (measured: fileName, dirPath, title,
// subTitle; attribute, Common.size in KB as 8 bytes; timeModified, row_time.h). It shows a date
// (0x50dc0, 0x50ca8):
// the time taken as UTC (cellRtcGetTick), in the console's time zone (cellRtcConvertUtcToLocalTime,
// cellRtcSetTick), formatted by paf::DateTime::Format with "%c". A save cannot be copied (0x13430)
// when its attribute's lowest bit is set or its broken attribute is not 0, each read as a word.
#include "row_data.h"

#include <cell/rtc.h>
#include <stddef.h>
#include <stdint.h>

#include "db_field.h"
#include "paf.h"
#include "row_time.h"
#include "vtable.h"

#define DATA_INTERFACE_SLOT 0x20
#define CLASS_SLOT 0x1c
#define ATTRIBUTE_INTERFACE 0x04cba4b668384878ULL
#define ATTRIBUTE_SLOT 8
#define BUILD_INTERFACE 0x5f4253f120862463ULL
#define BUILD_PREPARE_SLOT 0x38
#define BUILD_SLOT 8
#define RELEASE_SLOT 0x10
// The row classes ps3_savedata_plugin builds (its 0x2072c, 0x20770): the savedata delegate's, and
// another savedata class.
#define SAVEDATA_CLASS 0x39c8ebbbfc8a47efULL
#define SAVEDATA_OTHER_CLASS 0xa0ac24e53f4144e9ULL
#define TIME_KEY "Ps3SaveData:Ps3SaveData.timeModified"
#define SIZE_KEY "Ps3SaveData:Common.size"
#define ATTRIBUTE_KEY "Ps3SaveData:Ps3SaveData.attribute"
#define BROKEN_KEY "Ps3SaveData:Ps3SaveData.broken"
#define NO_COPY_BIT 1u

/** An interface of a row's data, asked for as ps3_savedata_plugin asks; NULL when none. */
static void *data_interface(void *item_data, uint64_t id)
{
    if (item_data == NULL)
    {
        return NULL;
    }
    typedef int (*query)(void *object, uint64_t interface_id, void **found);
    void *found __attribute__((aligned(16))) = NULL;
    ((query)virtual_function(item_data, DATA_INTERFACE_SLOT))(item_data, id, &found);
    return found;
}

/** An attribute's bytes; NULL when the row has none of the key. */
static const uint8_t *attribute(void *item_data, const char *key)
{
    void *attributes = data_interface(item_data, ATTRIBUTE_INTERFACE);
    if (attributes == NULL)
    {
        return NULL;
    }
    typedef const uint8_t *(*value)(void *object, const char *key, int fallback);
    return ((value)virtual_function(attributes, ATTRIBUTE_SLOT))(attributes, key, 0);
}

/** A big-endian word of an attribute's bytes. */
static uint32_t word_at(const uint8_t *bytes, int index)
{
    const uint8_t *at = bytes + 4 * index;
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

const char *row_data_text(void *item_data, const char *key)
{
    return (const char *)attribute(item_data, key);
}

int row_data_date(void *item_data, unsigned short *units, size_t room)
{
    if (room > 0)
    {
        units[0] = 0;
    }
    const uint8_t *time = attribute(item_data, TIME_KEY);
    if (time == NULL || room == 0)
    {
        return 0;
    }
    row_time stored;
    if (!row_time_read(time, &stored))
    {
        return 0;
    }
    CellRtcDateTime utc = {(uint16_t)stored.year,
                           (uint16_t)stored.month,
                           (uint16_t)stored.day,
                           (uint16_t)stored.hour,
                           (uint16_t)stored.minute,
                           (uint16_t)stored.second,
                           0};
    CellRtcTick utc_tick;
    CellRtcTick local_tick;
    CellRtcDateTime local;
    if (cellRtcGetTick(&utc, &utc_tick) != 0 ||
        cellRtcConvertUtcToLocalTime(&utc_tick, &local_tick) != 0 ||
        cellRtcSetTick(&local, &local_tick) != 0)
    {
        return 0;
    }
    local.microsecond = 0;
    static const unsigned short kFormat[] = {'%', 'c', 0};
    DateTime_Format(&local, units, (unsigned int)room, kFormat);
    return units[0] != 0;
}

int row_data_kilobytes(void *item_data, uint32_t *kilobytes)
{
    // A row's attribute comes without a count of its bytes: a size has 8.
    return db_field_kilobytes(attribute(item_data, SIZE_KEY), DB_FIELD_SIZE_BYTES, kilobytes);
}

int row_data_cannot_copy(void *item_data)
{
    const uint8_t *flags = attribute(item_data, ATTRIBUTE_KEY);
    const uint8_t *broken = attribute(item_data, BROKEN_KEY);
    return (flags != NULL && (word_at(flags, 0) & NO_COPY_BIT) != 0) ||
           (broken != NULL && word_at(broken, 0) != 0);
}

int row_data_build(void *item_data, void *item, void *heap, void *pool)
{
    if (item_data == NULL || item == NULL)
    {
        return 0;
    }
    typedef uint64_t (*class_of)(void *object);
    const uint64_t row_class = ((class_of)virtual_function(item_data, CLASS_SLOT))(item_data);
    void *built = row_class == SAVEDATA_CLASS || row_class == SAVEDATA_OTHER_CLASS
                      ? data_interface(item_data, BUILD_INTERFACE)
                      : NULL;
    if (built == NULL)
    {
        return 0;
    }
    typedef void (*prepare)(void *object);
    ((prepare)virtual_function(built, BUILD_PREPARE_SLOT))(built);
    typedef void (*build)(void *object, void *item, void *heap, void *pool, int zero);
    ((build)virtual_function(built, BUILD_SLOT))(built, item, heap, pool, 0);
    return 1;
}

void row_data_release(void *built, void *item)
{
    if (built != NULL)
    {
        typedef void (*release)(void *object, void *item);
        ((release)virtual_function(built, RELEASE_SLOT))(built, item);
    }
}
