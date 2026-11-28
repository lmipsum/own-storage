// SPDX-License-Identifier: GPL-3.0-or-later
// What the save menu asks the app for, as its xmbPlace's action file holds it, which the app's
// TakeXmbAction reads as it starts.

#ifndef OWNS_APP_ACTION_H
#define OWNS_APP_ACTION_H

#include <stddef.h>

#include "destination.h"
#include "save_batch.h"

// The actions, for one save or several: a first line, then one save folder's name a line, "\n"
// between the lines and none after the last; a save's Delete and its game folder's are a delete of
// their saves, as Delete Multiple's. A copy's first line names where the saves go: a user of this
// PS3 by the 8 digits of their home folder, or a USB device by the 3 digits of its /dev_usb name.
// An upload names the logged-in user's own saves, to be copied to the cloud; a name marked with
// APP_ACTION_OVERWRITE_MARK is one whose save of the same name there the user chose to replace on
// its conflict page, which the app replaces only so.
//   copy:user:00000001        copy:usb:000        delete        upload
#define APP_ACTION_COPY_TO_USER "copy:user:"
#define APP_ACTION_COPY_TO_USB "copy:usb:"
#define APP_ACTION_DELETE_SAVES "delete"
#define APP_ACTION_UPLOAD_SAVES "upload"
#define APP_ACTION_OVERWRITE_MARK "+"

/**
 * The app's copy action's first line for a destination: "copy:user:<8 digits>" or
 * "copy:usb:<3 digits>".
 * @return the line's length; 0 when it does not fit
 */
size_t app_action_copy_line(const destination *where, char *text, size_t room);

/**
 * Leaves an action for several saves: its first line, then the names of the batch's selected
 * saves, each marked when the user chose to replace the destination's save of its name. Nothing
 * is written when a name is not one a save folder can have.
 * @param first_line one of the actions for several saves, with its destination for a copy
 * @return 1 when it was written, and the app is to start
 */
int app_action_write_batch(const char *first_line, const save_batch *saves);

#endif
