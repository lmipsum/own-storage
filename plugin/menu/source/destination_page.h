// SPDX-License-Identifier: GPL-3.0-or-later
// The destination chooser of a copy, as the Saved Data Utility has it: "Select the destination."
// over the system's list dialog of the destinations present.

#ifndef OWNS_DESTINATION_PAGE_H
#define OWNS_DESTINATION_PAGE_H

#include "batch_flow.h"

/**
 * Opens the chooser on the list page. X on a destination sets flow->chosen and tells
 * batch_menu_destination_chosen; O tells batch_menu_back.
 * @return 1 when it opened
 */
int destination_page_open(batch_flow *flow);

#endif
