// SPDX-License-Identifier: GPL-3.0-or-later
// A user's home is /dev_hdd0/home/<8 digits>, with its saved data in savedata; a USB device is
// /dev_usb<3 digits>, with its saved data in PS3/SAVEDATA.
#include "destination.h"

#include "owns_paths.h"
#include "owns_text.h"

#define USB_DIRECTORY "/dev_usb"
#define USER_SAVEDATA "/savedata/"
#define USB_SAVEDATA "/PS3/SAVEDATA/"
#define PATH_BYTES 128

size_t destination_root(const destination *where, char *path, size_t room)
{
    if (where->kind == DESTINATION_USB)
    {
        const size_t length = owns_text_append(path, 0, room, USB_DIRECTORY);
        return owns_text_put_decimal(path, length, room, where->number, DESTINATION_USB_DIGITS);
    }
    size_t length = owns_text_append(path, 0, room, DESTINATION_HOMES "/");
    return owns_text_put_decimal(path, length, room, where->number, DESTINATION_USER_DIGITS);
}

size_t destination_save_folder(const destination *where, const char *name, char *path, size_t room)
{
    if (where->kind == DESTINATION_CLOUD)
    {
        path[0] = '\0';
        return 0;
    }
    size_t length = destination_root(where, path, room);
    length = owns_text_append(path, length, room,
                              where->kind == DESTINATION_USB ? USB_SAVEDATA : USER_SAVEDATA);
    return owns_text_append(path, length, room, name);
}

int destination_has_save(const destination *where, const char *name)
{
    // The cloud has the saves the app's row index lists, as the app last listed them.
    if (where->kind == DESTINATION_CLOUD)
    {
        return where->saves != NULL && save_batch_index(where->saves, name) < where->saves->count;
    }
    char path[PATH_BYTES];
    destination_save_folder(where, name, path, sizeof path);
    return owns_file_exists(path);
}
