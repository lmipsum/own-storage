// SPDX-License-Identifier: GPL-3.0-or-later
// The screen's button hints, X and O with a word each, as the system's full-screen pages show them.

#ifndef OWNS_BUTTON_HINTS_H
#define OWNS_BUTTON_HINTS_H

/** What O's hint says. */
enum back_hint
{
    /** The system's "Back". */
    BACK_HINT_BACK,
    /**
     * The system's "Cancel", as on the Saved Data Utility's conflict page and its delete in
     * progress.
     */
    BACK_HINT_CANCEL,
};

/** Shows X's hint with the system's "Enter", and O's with its word. */
void button_hints_show(enum back_hint back);

/**
 * Shows only O's hint, with its word: "Back" as over a message that X does not answer, "Cancel" as
 * over the Saved Data Utility's delete in progress.
 */
void button_hints_show_back_only(enum back_hint back);

/** Hides both hints, and gives O's the system's "Back" again for whoever shows it next. */
void button_hints_hide(void);

#endif
