// SPDX-License-Identifier: GPL-3.0-or-later
// A user's name is the first line of their home's localusername; a USB device is present when its
// folder is (destination.h).
#include "destination_list.h"

#include <cell/fs/cell_fs_file_api.h>

#include "menu_text.h"
#include "owns_text.h"
#include "utf8.h"
#include "widget_text.h"
#include "xsetting.h"

#define USER_NAME_FILE "/localusername"
// The USB devices the PS3 names: /dev_usb000 to /dev_usb007.
#define USB_DEVICES 8
// A user's name has at most 16 characters of up to 3 bytes each.
#define USER_NAME_BYTES 64
#define PATH_BYTES 128

static const menu_label kUsbName = {"msg_usb_id", 1};

/** The number of a home folder's name: exactly DESTINATION_USER_DIGITS digits; -1 for any other
 * name. */
static int64_t user_number(const char *name)
{
    uint32_t number = 0;
    int digits = 0;
    for (; name[digits] >= '0' && name[digits] <= '9'; ++digits)
    {
        number = number * 10 + (uint32_t)(name[digits] - '0');
    }
    return digits == DESTINATION_USER_DIGITS && name[digits] == '\0' ? (int64_t)number : -1;
}

/** The other users' numbers, ascending, as their home folders are. */
static uint32_t other_users(uint32_t current, destination *destinations, uint32_t room)
{
    int directory;
    if (cellFsOpendir(DESTINATION_HOMES, &directory) != 0)
    {
        return 0;
    }
    uint32_t count = 0;
    CellFsDirent entry;
    uint64_t read = 0;
    while (count < room && cellFsReaddir(directory, &entry, &read) == 0 && read > 0)
    {
        const int64_t number = user_number(entry.d_name);
        if (number < 0 || (uint32_t)number == current)
        {
            continue;
        }
        // Sorted as it goes in: the folders come in no set order.
        uint32_t at = count++;
        for (; at > 0 && destinations[at - 1].number > (uint32_t)number; --at)
        {
            destinations[at] = destinations[at - 1];
        }
        destinations[at] = (destination){DESTINATION_USER, (uint32_t)number, NULL};
    }
    cellFsClosedir(directory);
    return count;
}

int destination_current_user(destination *where)
{
    const int32_t current = xsetting_users()->GetCurrentUserNumber();
    *where = (destination){DESTINATION_USER, current > 0 ? (uint32_t)current : 0, NULL};
    return current > 0;
}

/** The USB devices present, by their numbers. */
static uint32_t usb_devices(destination *destinations, uint32_t room)
{
    uint32_t count = 0;
    for (uint32_t device = 0; device < USB_DEVICES && count < room; ++device)
    {
        const destination usb = {DESTINATION_USB, device, NULL};
        char path[PATH_BYTES];
        destination_root(&usb, path, sizeof path);
        if (owns_file_exists(path))
        {
            destinations[count++] = usb;
        }
    }
    return count;
}

uint32_t destination_list(destination *destinations, uint32_t room)
{
    uint32_t count = 0;
    destination current;
    if (destination_current_user(&current) && room > 0)
    {
        destinations[count++] = current;
    }
    count += usb_devices(destinations + count, room - count);
    return count + other_users(current.number, destinations + count, room - count);
}

/** The system's "USB Device (%1)", %1 the device's number, as UTF-8. */
static size_t usb_name(uint32_t device, char *text, size_t room)
{
    char digits[DESTINATION_USB_DIGITS + 1] = "";
    owns_text_put_decimal(digits, 0, sizeof digits, device, DESTINATION_USB_DIGITS);
    unsigned short units[WIDGET_TEXT_UNITS];
    menu_text_with_count(&kUsbName, digits, units, WIDGET_TEXT_UNITS);
    return utf8_from_utf16(units, text, room);
}

size_t destination_name(const destination *where, char *text, size_t room)
{
    if (where->kind == DESTINATION_USB)
    {
        return usb_name(where->number, text, room);
    }
    char path[PATH_BYTES];
    const size_t length = destination_root(where, path, sizeof path);
    owns_text_append(path, length, sizeof path, USER_NAME_FILE);
    char name[USER_NAME_BYTES];
    if (owns_read_file(path, name, sizeof name) < 0)
    {
        name[0] = '\0';
    }
    size_t end = 0;
    while (name[end] != '\0' && name[end] != '\n' && name[end] != '\r')
    {
        ++end;
    }
    name[end] = '\0';
    return owns_text_append(text, 0, room, name);
}
