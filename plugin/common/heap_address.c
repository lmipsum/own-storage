// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH allocates its objects, and ours, between 0x20000000 and 0x30000000 (4.82/4.88).
#include "heap_address.h"

#include "owns_text.h"

#define HEAP_START 0x20000000u
#define HEAP_END 0x30000000u
#define HEAP_ALIGNMENT 4u
#define MARK "owns"
#define MARK_BYTES 4
#define RECORD_BYTES (MARK_BYTES + OWNS_HEX_DIGITS)

int heap_range_valid(uint32_t address, uint32_t size)
{
    return address >= HEAP_START && address < HEAP_END && size < HEAP_END - address;
}

int heap_address_valid(uint32_t address, uint32_t size)
{
    return heap_range_valid(address, size) && (address & (HEAP_ALIGNMENT - 1)) == 0;
}

int heap_address_write(const char *path, const void *address)
{
    char text[RECORD_BYTES + 1];
    size_t length = owns_text_append(text, 0, sizeof text, MARK);
    length = heap_address_put_hex(text, length, sizeof text, address);
    return length == RECORD_BYTES && owns_write_file(path, text);
}

void *heap_address_read(const char *path, uint32_t size)
{
    char text[RECORD_BYTES + 1];
    if (owns_read_file(path, text, sizeof text) != RECORD_BYTES)
    {
        return NULL;
    }
    for (int i = 0; i < MARK_BYTES; ++i)
    {
        if (text[i] != MARK[i])
        {
            return NULL;
        }
    }
    int valid = 1;
    const uint32_t address = owns_text_get_hex(text + MARK_BYTES, &valid);
    return valid && heap_address_valid(address, size) ? (void *)(uintptr_t)address : NULL;
}

size_t heap_address_put_hex(char *text, size_t length, size_t room, const void *address)
{
    if (length + OWNS_HEX_DIGITS >= room)
    {
        return length;
    }
    length = owns_text_put_hex(text, length, (uint32_t)(uintptr_t)address);
    text[length] = '\0';
    return length;
}
