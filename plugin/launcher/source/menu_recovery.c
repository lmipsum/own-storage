// SPDX-License-Identifier: GPL-3.0-or-later
// Recovery runs on the launcher's thread, not in paf's job as the menu's own work does: it is for a
// menu that keeps the input, which may be because that job's work for it no longer runs, and work
// handed to the job would then never run either. paf's job may still have work queued for the
// view: taking the dialog away may call its answer handler, which is code of the view's module.
// So the view is not unloaded here; its release is requested, which the launcher takes on its
// next round, after the closes asked for here.
#include "menu_recovery.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "batch_flow.h"
#include "button_hints.h"
#include "heap_address.h"
#include "menu_release.h"
#include "option_menu_close.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "paf.h"
#include "vshcommon.h"
#include "xmb_backdrop.h"
#include "xmb_state.h"

// What is known of a vsh::MessageDialog's size: its vtable word.
#define MESSAGE_DIALOG_BYTES 4

/** Takes away the dialog the view left open, which OWNS_DIALOG_OPEN names. */
static void hide_dialog(void)
{
    void *dialog = heap_address_read(OWNS_DIALOG_OPEN, MESSAGE_DIALOG_BYTES);
    cellFsUnlink(OWNS_DIALOG_OPEN);
    if (dialog != NULL)
    {
        MessageDialog_HideDelete(dialog);
        owns_log_value("dialog taken away", (uint32_t)(uintptr_t)dialog);
    }
}

void menu_recover(void)
{
    hide_dialog();
    // A batch's own dialogs and list go with it; it is freed a whole round later (batch_ended.h).
    // A flow that paf's job ended meanwhile is still named open until batch_flow_end takes its
    // file away; it is taken down, released and handed over already, and twice would free it twice.
    batch_flow *flow = batch_flow_live(batch_flow_open());
    if (flow != NULL)
    {
        batch_flow_take_down(flow);
    }
    const int view = View_Find(OWNS_MENU_VIEW);
    if (view != 0)
    {
        option_menu_close(view);
        View_PageClose(view, OWNS_DIALOG_PAGE);
        View_PageClose(view, OWNS_DELETE_PAGE);
        View_PageClose(view, OWNS_INFO_PAGE);
        View_PageClose(view, OWNS_CONFLICT_PAGE);
        View_PageClose(view, OWNS_FRAME_PAGE);
        View_PageClose(view, OWNS_LIST_PAGE);
    }
    if (flow != NULL)
    {
        batch_flow_release(flow);
        batch_flow_end(flow);
    }
    button_hints_hide();
    // Which look a page left is not known here; each is put back with its own close.
    xmb_backdrop_clear(XMB_BACKDROP_INFO);
    xmb_backdrop_clear(XMB_BACKDROP_UTILITY);
    xmb_state_restore();
    cellFsUnlink(OWNS_MENU_TARGET);
    if (view != 0)
    {
        menu_release_request(MENU_RELEASE_ONLY);
    }
}
