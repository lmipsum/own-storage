// SPDX-License-Identifier: GPL-3.0-or-later
// The conflict page of a copy of several saves, as the Saved Data Utility shows it for a save the
// destination has already: the save's thumbnail and texts on the list page, the system's message
// top right, and under it OK, where the destination refuses the save, or Overwrite and Save and
// Do Not Save, where it takes it over its own, as the cloud does for the user's saves, and the
// "Apply to All" box (a copy of ps3_savedata_plugin's page_plugin_select_ow_cnf).

#ifndef OWNS_CONFLICT_PAGE_H
#define OWNS_CONFLICT_PAGE_H

#include "batch_flow.h"

/** Shows the page for the save flow->conflict, opening it the first time; 0 if it did not. */
int conflict_page_show(batch_flow *flow);

/** Hides the page's message, buttons and save for a question over it. */
void conflict_page_hide(batch_flow *flow);

/** Shows the page again and gives it the input, as after the question whether to cancel. */
void conflict_page_resume(batch_flow *flow);

/** X on one of the page's buttons. */
void conflict_page_push(batch_flow *flow, void *button);

/** Down on OK or Do Not Save: the focus moves to "Apply to All" while it shows. */
void conflict_page_focus_down(batch_flow *flow);

/** Up on OK or Do Not Save: the focus moves to "Overwrite and Save" while it shows. */
void conflict_page_focus_up(batch_flow *flow);

/** A button gets or loses the focus: its glow follows, as the system's buttons have it. */
void conflict_page_focus(void *button, int focused);

#endif
