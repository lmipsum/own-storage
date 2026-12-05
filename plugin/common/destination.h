// SPDX-License-Identifier: GPL-3.0-or-later
// Where a copy of saves in the cloud goes, as the Saved Data Utility offers it: a user of this
// PS3, or a USB device; and where a copy of the logged-in user's saves goes, the cloud.

#ifndef OWNS_DESTINATION_H
#define OWNS_DESTINATION_H

#include <stddef.h>
#include <stdint.h>

#include "save_batch.h"

/** A destination's kind. */
enum destination_kind
{
    /** A user of this PS3, whose saved data is in /dev_hdd0/home/<8 digits>/savedata. */
    DESTINATION_USER,
    /** A USB device, /dev_usb<3 digits>, whose saved data is in its PS3/SAVEDATA. */
    DESTINATION_USB,
    /** The cloud, whose saves the app's row index lists; it has no number and no folder here. */
    DESTINATION_CLOUD,
};

// The users' home folders.
#define DESTINATION_HOMES "/dev_hdd0/home"
// The digits of a user's home folder and of a USB device's name.
#define DESTINATION_USER_DIGITS 8
#define DESTINATION_USB_DIGITS 3

/** A destination: its kind, and the user's or the device's number. */
typedef struct
{
    enum destination_kind kind;
    uint32_t number;
    /**
     * The cloud's saves (save_batch_of_cloud), read once for all the saves a copy asks of; NULL
     * for the other kinds.
     */
    save_batch *saves;
} destination;

// More destinations than the chooser lists are left out: the logged-in user first, then USB
// devices, then the other users.
#define DESTINATIONS_MAX 24

/**
 * A user's home folder, or a USB device's folder.
 * @return its bytes
 */
size_t destination_root(const destination *where, char *path, size_t room);

/**
 * The folder a save of a name has at a destination, whether or not it is there.
 * @return its bytes; 0, and the path empty, for the cloud, which has no folder here
 */
size_t destination_save_folder(const destination *where, const char *name, char *path, size_t room);

/** Whether the destination has a save folder of a name already; the cloud, a save of the name. */
int destination_has_save(const destination *where, const char *name);

#endif
