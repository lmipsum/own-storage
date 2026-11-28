// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_finish.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "button_hints.h"
#include "menu_release.h"
#include "option_menu_close.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "paf.h"
#include "xmb_backdrop.h"
#include "xmb_state.h"

/** The menu's last steps once the XMB has the input: the target goes, the launcher takes over. */
static void hand_over(enum menu_end end)
{
    cellFsUnlink(OWNS_MENU_TARGET);
    menu_release_request(end == MENU_END_SWITCH_LIST ? MENU_RELEASE_SWITCH_LIST
                                                     : MENU_RELEASE_ONLY);
    // After the release, so that the launcher unloads the view before it starts the app.
    if (end == MENU_END_START_APP)
    {
        owns_log(owns_write_file(OWNS_LAUNCH_REQUEST, "launch") ? "launch requested"
                                                                : "launch not requested");
    }
}

/** Closes one of the view's pages; one that is not open stays so. */
static void close_page(int view, const char *page)
{
    owns_log(page);
    owns_log_value("page closed", (uint32_t)View_PageClose(view, page));
}

void menu_end_closed(enum menu_end end)
{
    if (end == MENU_END_PAGE_OPEN)
    {
        return;
    }
    xmb_state_restore();
    hand_over(end);
}

void menu_close_menu(int view, enum menu_end end)
{
    owns_log_value("option menu closed", (uint32_t)option_menu_close(view));
    menu_end_closed(end);
}

void menu_close_pages(int view, enum menu_pages pages, enum menu_end end)
{
    // Its hint and the XMB's looks go back first, each look with its own close, and the XMB has
    // the input before the pages close, so that neither stays on a page's widget.
    button_hints_hide();
    // An information page is shown over either look; both are put back, as recovery does.
    if (pages == MENU_PAGES_INFO)
    {
        xmb_backdrop_clear(XMB_BACKDROP_INFO);
    }
    xmb_backdrop_clear(XMB_BACKDROP_UTILITY);
    xmb_state_restore();
    switch (pages)
    {
    case MENU_PAGES_QUESTION:
        close_page(view, OWNS_DIALOG_PAGE);
        close_page(view, OWNS_DELETE_PAGE);
        break;
    case MENU_PAGES_BATCH:
        close_page(view, OWNS_DIALOG_PAGE);
        close_page(view, OWNS_CONFLICT_PAGE);
        close_page(view, OWNS_FRAME_PAGE);
        close_page(view, OWNS_LIST_PAGE);
        break;
    case MENU_PAGES_INFO:
    default:
        close_page(view, OWNS_INFO_PAGE);
        break;
    }
    hand_over(end == MENU_END_PAGE_OPEN ? MENU_END_CLOSE : end);
}
