// SPDX-License-Identifier: GPL-3.0-or-later
// The Saved Data Utility sets O's word itself, from the VSH, after it opens its "Deleting..."
// dialog (ps3_savedata_plugin 0x1fda4: system_plugin's msg_cancel). The system's message dialog
// keeps the word O had as it opens, sets "Back", and sets the kept word again as it closes
// (msgdialog_plugin in basic_plugins.sprx, 0xd240 and 0xd03c); its page is open from after the
// first until the second. So "Cancel" is set only while that page is open, and goes with the
// dialog.
// The launcher's thread only finds the dialog's page and asks for a one-shot timer on it; the hint
// is set in the timer's callback, in paf's job, where the dialog sets and restores the word too,
// once the request and the page are found still there. The timer goes with the page. Only arming
// it is left to the launcher's thread: while the app runs, the save menu's view, whose code runs in
// paf's job, is not loaded, and nothing else of the plugins' is there to arm it from.
#include "cancel_hint.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "button_hints.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"

#define DIALOG_VIEW "msgdialog_plugin"
#define DIALOG_PAGE "page_msgdialog"
#define CANCEL_HINT_TIMER 0x7d
// A frame: the callback comes in paf's job's next round.
#define CANCEL_HINT_DELAY_MILLISECONDS 16.666f

/** The message dialog's page while it is open; NULL otherwise. */
static void *dialog_page(void)
{
    const int view = View_Find(DIALOG_VIEW);
    return view != 0 ? View_FindWidget(view, DIALOG_PAGE) : NULL;
}

/** In paf's job: the hint, if the app still asks for it and the dialog is still open. */
static void on_cancel_hint_due(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    (void)data;
    CellFsStat status;
    if (cellFsStat(OWNS_CANCEL_HINT_REQUEST, &status) != 0 || dialog_page() != page)
    {
        return;
    }
    cellFsUnlink(OWNS_CANCEL_HINT_REQUEST);
    button_hints_show_back_only(BACK_HINT_CANCEL);
    owns_log("cancel hint set on the app's bar");
}

void cancel_hint_round(void)
{
    CellFsStat status;
    if (cellFsStat(OWNS_CANCEL_HINT_REQUEST, &status) != 0)
    {
        return;
    }
    void *page = dialog_page();
    if (page != NULL)
    {
        PhHandler_SetTimerCB(page, CANCEL_HINT_TIMER, on_cancel_hint_due, NULL,
                             CANCEL_HINT_DELAY_MILLISECONDS);
    }
}
