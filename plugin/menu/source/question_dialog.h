// SPDX-License-Identifier: GPL-3.0-or-later
// The system's dialog over a full-screen page, as the Saved Data Utility shows its questions and
// messages: on an empty page of its own, answered through a callback in paf's job.

#ifndef OWNS_QUESTION_DIALOG_H
#define OWNS_QUESTION_DIALOG_H

#include "vsh_types.h"

/** What a dialog is, which sets its buttons as the Saved Data Utility's own of the kind. */
enum question_kind
{
    /** Yes and No, before saves are deleted. */
    QUESTION_DELETE,
    /** Yes and No, before a copy is cancelled. */
    QUESTION_CANCEL,
    /** Yes and No, before the user's saves are copied to the cloud. */
    QUESTION_COPY,
    /** A message with no answer but O. */
    QUESTION_NOTICE,
};

// The answer of Yes, and of O; the Saved Data Utility tells No by neither (its 0x1e8d0).
#define QUESTION_YES 0
#define QUESTION_BACK (-1)

/**
 * A dialog's answer, in paf's job once the dialog has gone by itself.
 * @param result QUESTION_YES for Yes
 * @param data the view, as an integer
 */
typedef void (*question_answer)(int result, void *data);

/**
 * A dialog's text as the VSH's std::wstring, which a dialog copies as it opens: in place when it
 * fits, else pointing at the units, which must stay until then.
 * @param units UTF-16, NUL-ended
 */
vsh_wstring question_dialog_text(unsigned short *units);

/**
 * Opens a dialog on the view's dialog page, which gets the input; the dialog is kept for recovery
 * until question_dialog_answered.
 * @param text UTF-16, NUL-ended; the dialog copies it
 * @return the dialog; NULL when it did not open
 */
void *question_dialog_open(int view, const unsigned short *text, enum question_kind kind,
                           question_answer on_answer);

/** To be called by an answer's handler first: the dialog is gone, and recovery leaves it alone. */
void question_dialog_answered(void);

#endif
