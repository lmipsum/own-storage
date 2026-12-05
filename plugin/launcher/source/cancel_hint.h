// SPDX-License-Identifier: GPL-3.0-or-later
// O's "Cancel" on the app's copy and delete bars, as the Saved Data Utility shows it on its delete
// in progress: the system's message dialog, which the app's bar is, only ever shows "Back".

#ifndef OWNS_CANCEL_HINT_H
#define OWNS_CANCEL_HINT_H

/**
 * Once the app asked for O's "Cancel" (OWNS_CANCEL_HINT_REQUEST) and the message dialog is open,
 * has paf's job give it the hint, unless the ask or the dialog is gone by then; until the dialog
 * is open the ask waits for the next round.
 */
void cancel_hint_round(void);

#endif
