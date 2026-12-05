// SPDX-License-Identifier: GPL-3.0-or-later
// The XMB's rows start Own Storage through this VSH plugin, the way its own icon starts it. The
// app's results show through it too, as the XMB's notifications, and the saves it downloaded are
// registered through it in the system's saved data list; its copy and delete bars get the system's
// "Cancel" from it. And Triangle on one of the app's save or game folder rows opens the save
// menu, whose view (plugin/menu) the plugin loads and unloads, as X on the row that copies the
// user's saves to the cloud opens their selection; a save row the focus rests on gets the
// system's info panel (row_panel.h).
//
// The module's only segment is read-only once loaded, as the PS3 refuses to load a segment that
// is both writable and executable; so nothing here writes to a global, and the thread runs until
// the console shuts down.

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/prx_module.h>
#include <sys/systime.h>
#include <sys/thread.h>

#include "app_start.h"
#include "batch_flow.h"
#include "cancel_hint.h"
#include "item_menu.h"
#include "menu_recovery.h"
#include "menu_view.h"
#include "notices.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "pad.h"
#include "paf.h"
#include "row_panel.h"
#include "save_register.h"

// Triangle and X are polled about 30 times a second, so a short press is not missed; the request
// files are looked at every ninth poll, about every 0.3 s.
static const unsigned int kPadPollMicroseconds = 33333;
static const int kPadPollsPerRound = 9;
// The watching thread waits most of the time; its stack holds an item's texts and a list's URL,
// which the save menu reads.
static const s32 kThreadPriority = 3000;
static const u64 kThreadStackBytes = 0x8000;

/**
 * Waits for the rows' requests, the app's results, downloaded saves and bars, the save menu's
 * release, the recovery request, Triangle and X; keeps the selection page's rows up, and frees its
 * batch once it ended; keeps the save rows' info panel's timer armed.
 */
static void watch(void *unused)
{
    (void)unused;
    // The results taken but not shown yet; the thread's own, as nothing here writes to a global.
    char notices[NOTICES_BYTES];
    uint64_t taken = 0;
    // A request left from before the console started, as when the user used a row before the
    // restart that loads this plugin, would start the app unasked.
    cellFsUnlink(OWNS_LAUNCH_REQUEST);
    // Results left so would be shown as new, and a bar's ask would go to another dialog.
    cellFsUnlink(NOTICES_FILE);
    cellFsUnlink(OWNS_CANCEL_HINT_REQUEST);
    // No save menu is open yet.
    cellFsUnlink(OWNS_MENU_TARGET);
    cellFsUnlink(OWNS_MENU_RELEASE);
    cellFsUnlink(OWNS_MENU_REFOCUS);
    cellFsUnlink(OWNS_XMB_STATE);
    cellFsUnlink(OWNS_DIALOG_OPEN);
    // A query's address from before the console started; no worker of it runs now.
    cellFsUnlink(OWNS_QUERY_OPEN);
    batch_flow_forget();
    // The app's register request, and one taken whose batch a shutdown cut short, are kept: their
    // saves are still to be registered.
    save_register registry;
    save_register_init(&registry);
    // The VSH's pad state and the buttons' last states: the thread's own. Without the pad state,
    // the save menu does not open; the rest works as before.
    vsh_pad pad = pad_find();
    if (!pad_found(&pad))
    {
        owns_log("pad state not found: Triangle and X are off");
    }
    int triangle_was_down = 0;
    int enter_was_down = 0;
    // The info panel's state, which its timer in paf's job keeps once armed: the thread's own, as
    // the thread outlives every page the timer may be on.
    row_panel panel;
    row_panel_init(&panel);
    for (;;)
    {
        // The view's unload is asked for before the app a menu row asked for starts.
        const int released = menu_view_take_release();
        CellFsStat status;
        // The request waits a round after the save menu's view was released, and while it is
        // still loaded: game_ext_plugin is only asked for once paf is done with the view.
        if (!released && cellFsStat(OWNS_LAUNCH_REQUEST, &status) == 0 && !menu_view_loaded())
        {
            cellFsUnlink(OWNS_LAUNCH_REQUEST);
            app_start();
        }
        if (cellFsStat(OWNS_MENU_REFOCUS, &status) == 0)
        {
            cellFsUnlink(OWNS_MENU_REFOCUS);
            menu_recover();
        }
        batch_flow_free_ended();
        cancel_hint_round();
        row_panel_round(&panel);
        if (cellFsStat(NOTICES_FILE, &status) == 0)
        {
            notices_take(notices, &taken);
        }
        // They show once the user is back on the XMB, with explore_plugin loaded, whose texts they
        // use; while the app runs they would show without them.
        if (taken > 0 && View_Find("explore_plugin") != 0)
        {
            notices_show(notices, taken);
            taken = 0;
        }
        // The app's downloads are registered on the XMB too, as explore_plugin runs the commands;
        // not while a game runs, as the in-game XMB loads explore_plugin while the app may still
        // write the request, nor while the save menu is open, whose commands they would hold up.
        if (save_register_waiting(&registry) && View_Find("explore_plugin") != 0 &&
            View_Find("game_plugin") == 0 && !menu_view_loaded())
        {
            save_register_round(&registry);
        }
        pad_read_settings(&pad);
        for (int poll = 0; poll < kPadPollsPerRound; ++poll)
        {
            if (pad_pressed(&pad, PAD_TRIANGLE, &triangle_was_down))
            {
                item_menu_open_for_focused_item();
            }
            if (pad_pressed(&pad, PAD_ENTER, &enter_was_down))
            {
                item_menu_open_for_upload_row();
            }
            sysUsleep(kPadPollMicroseconds);
        }
    }
}

int module_start(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    sys_ppu_thread_t thread;
    sysThreadCreate(&thread, watch, NULL, kThreadPriority, kThreadStackBytes, 0,
                    (char *)"owns_launcher");
    return SYS_PRX_RESIDENT;
}

int module_stop(size_t args, void *argp)
{
    (void)args;
    (void)argp;
    return SYS_PRX_RESIDENT;
}
