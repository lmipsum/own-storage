// SPDX-License-Identifier: GPL-3.0-or-later
// The destinations a copy of saves in the cloud can go to, as the Saved Data Utility lists them:
// the logged-in user, the USB devices present, and the other users of this PS3 by their names.

#ifndef OWNS_DESTINATION_LIST_H
#define OWNS_DESTINATION_LIST_H

#include <stddef.h>
#include <stdint.h>

#include "destination.h"

/**
 * The logged-in user as a destination.
 * @return 0 when no user is logged in, and the destination's number is 0
 */
int destination_current_user(destination *where);

/**
 * The destinations present in the Saved Data Utility's order, the logged-in user in the place of
 * its Online Storage row: the logged-in user, the USB devices by their numbers, then the other
 * users by theirs.
 * @param room the most kept; the rest are left out
 * @return how many were kept
 */
uint32_t destination_list(destination *destinations, uint32_t room);

/**
 * A destination's name as its row shows it, UTF-8: the user's name, or the system's "USB Device
 * (%1)" with the device's number.
 * @return its bytes
 */
size_t destination_name(const destination *where, char *text, size_t room);

#endif
