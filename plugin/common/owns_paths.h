// SPDX-License-Identifier: GPL-3.0-or-later
// The names and files the launcher, the save menu's view and the app agree on.

#ifndef OWNS_PATHS_H
#define OWNS_PATHS_H

// The installed app, as game_ext_plugin starts it, and its own folder.
#define OWNS_APP_FOLDER "OWNS00001"
#define OWNS_APP_DIR "/dev_hdd0/game/" OWNS_APP_FOLDER "/USRDIR/"
// The app's own save in each user's savedata, as its profileMarkerSave names it.
#define OWNS_PROFILE_SAVE OWNS_APP_FOLDER "-PROFILE"
// A row's script and the save menu leave what the app is to do in the action file, as the app's
// xmbPlace names it, then ask the launcher for the app with the launch request.
#define OWNS_ACTION_FILE OWNS_APP_DIR "xmb_action.txt"
#define OWNS_LAUNCH_REQUEST "/dev_hdd0/tmp/owns_launch"
// The view of the saves in the cloud the user chose on the XMB, as the app's xmbViewFile names
// it; the app lists the saves so the next time it writes its lists.
#define OWNS_VIEW_FILE OWNS_APP_DIR "xmb_view.txt"
// The app's index of its XMB rows (xmbRowsFile), beside its list files, and its lists of the saves
// to choose several from: a file a view, named after the view as the app's XmbSelectView names it.
#define OWNS_LIST_DIR "/dev_hdd0/xmlhost/game_plugin/"
#define OWNS_ROWS_FILE OWNS_LIST_DIR "owns_rows.txt"
#define OWNS_LIST_SUFFIX ".xml"
#define OWNS_SELECT_VIEW_STEM "owns_select_"
#define OWNS_SELECT_GAME_SEPARATOR "_"
// The save folders the app downloaded, a full path and "\n" a line, as its saveRegisterRequest
// names it; the launcher registers them in the system's saved data list (save_register.h).
#define OWNS_REGISTER_REQUEST "/dev_hdd0/tmp/owns_register"
// There while the app's copy or delete shows its bar, as its cancelHintRequest names it; the
// launcher gives that dialog O's "Cancel" (cancel_hint.h).
#define OWNS_CANCEL_HINT_REQUEST "/dev_hdd0/tmp/owns_cancel_hint"

// The save menu's plugin view and its pages in owns_menu.rco (plugin/menu/owns_menu.json): the
// option menu, the full-screen information page with the plane its list is made on, the delete
// question's page, and the empty page a question's dialog opens on.
#define OWNS_MENU_VIEW "owns_menu"
#define OWNS_MENU_PAGE "owns_menu"
#define OWNS_INFO_PAGE "owns_info"
#define OWNS_INFO_PLANE "owns_info_plane"
// The full-screen page of a delete question, a copy of the Saved Data Utility's.
#define OWNS_DELETE_PAGE "owns_delete"
#define OWNS_DIALOG_PAGE "owns_dialog"
// The dialog page's draw priority, that of the Saved Data Utility's page_dialog_fg (its 0x4dc):
// above its other pages' 0x31 and explore_plugin's list dialog, which show dimmed behind a dialog.
#define OWNS_DIALOG_PAGE_PRIORITY 0x2f
// What shows around the system's list dialog, a copy of the Saved Data Utility's selection page:
// the prompt, the count and size of the saves ticked, the button panel, and a conflicting save's
// texts. The frame's lines are a dialog on an empty page of its own; a copy's conflict page has
// the answers.
#define OWNS_LIST_PAGE "owns_list"
#define OWNS_FRAME_PAGE "owns_frame"
#define OWNS_CONFLICT_PAGE "owns_conflict"

// The row the menu acts on, which the launcher writes before it loads the view (menu_target.h).
#define OWNS_MENU_TARGET "/dev_hdd0/tmp/owns_menu_target"
// The view asks the launcher with it to unload the view, once the menu has closed.
#define OWNS_MENU_RELEASE "/dev_hdd0/tmp/owns_menu_release"
// What the XMB had the input on before the menu took it (xmb_state.h).
#define OWNS_XMB_STATE "/dev_hdd0/tmp/owns_xmb_state"
// The open question's dialog (heap_address.h), while it waits for an answer; recovery takes it
// away.
#define OWNS_DIALOG_OPEN "/dev_hdd0/tmp/owns_dialog_open"
// The open batch (batch_flow.h, heap_address.h), from its first page to its end; then a file of
// its own in OWNS_TMP_DIRECTORY (batch_ended.h) until the launcher has freed it.
#define OWNS_BATCH_OPEN "/dev_hdd0/tmp/owns_batch_open"
// The save menu's query of the system's database (save_query.h, heap_address.h), from its start
// until it is let go: the menu module's stop waits for its worker.
#define OWNS_QUERY_OPEN "/dev_hdd0/tmp/owns_query_open"
#define OWNS_TMP_DIRECTORY "/dev_hdd0/tmp"
// Recovery: when this file is there, the launcher closes whatever the menu has open and gives
// the input back to the XMB.
#define OWNS_MENU_REFOCUS "/dev_hdd0/tmp/owns_menu_refocus"

#endif
