// SPDX-License-Identifier: GPL-3.0-or-later
#include "db_field.h"

#include "save_folder_name.h"

/** A big-endian word of bytes. */
static uint32_t word_at(const uint8_t *at)
{
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

int db_field_is(const uint8_t *bytes, uint32_t length, const char *text)
{
    if (bytes == NULL)
    {
        return 0;
    }
    uint32_t at = 0;
    while (text[at] != '\0' && at < length && bytes[at] == (uint8_t)text[at])
    {
        ++at;
    }
    if (text[at] != '\0')
    {
        return 0;
    }
    // Only NULs may follow the text.
    while (at < length && bytes[at] == 0)
    {
        ++at;
    }
    return at == length;
}

size_t db_field_name(const uint8_t *bytes, uint32_t length, char *name)
{
    name[0] = '\0';
    if (bytes == NULL)
    {
        return 0;
    }
    uint32_t count = 0;
    while (count < length && bytes[count] != 0)
    {
        if (count == SAVE_FOLDER_NAME_MAX)
        {
            name[0] = '\0';
            return 0;
        }
        name[count] = (char)bytes[count];
        ++count;
    }
    name[count] = '\0';
    // Bytes after its NUL are no name's.
    for (uint32_t at = count; at < length; ++at)
    {
        if (bytes[at] != 0)
        {
            name[0] = '\0';
            return 0;
        }
    }
    if (!save_folder_name_valid(name, count))
    {
        name[0] = '\0';
        return 0;
    }
    return count;
}

int db_field_kilobytes(const uint8_t *bytes, uint32_t length, uint32_t *kilobytes)
{
    if (bytes == NULL || length != DB_FIELD_SIZE_BYTES || word_at(bytes) != 0)
    {
        return 0;
    }
    *kilobytes = word_at(bytes + 4);
    return 1;
}
