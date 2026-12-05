// SPDX-License-Identifier: GPL-3.0-or-later
// A copy or a delete of several saves in the cloud, or a copy of the logged-in user's saves to the
// cloud, from the first of its full-screen pages to its end: the selection page, the destination
// chooser, the conflict page. Its state lives on the
// VSH's heap and is found through a file, as the modules write no globals (their one segment is
// read-only): the save menu's view runs the pages and their timers in paf's job, and the
// launcher's thread, which stays, frees the state once the pages are gone, or takes them away
// when the view is stuck (menu_recovery.h).

#ifndef OWNS_BATCH_FLOW_H
#define OWNS_BATCH_FLOW_H

#include <stdint.h>

#include "destination.h"
#include "list_dialog.h"
#include "made_rows.h"
#include "paf_surface.h"
#include "row_texts.h"
#include "save_batch.h"

// The list dialogs' names, as explore_plugin knows them while they are open.
#define BATCH_SELECT_DIALOG "owns_select_dialog"
#define BATCH_DESTINATION_DIALOG "owns_destination_dialog"
// The logged-in user's saves on this PS3, as the Saved Data Utility lists them to choose several
// from (ps3_savedata_plugin's own query for its selection_src_dialog, 0x706e0): the system's
// database's saves of the user's savedata, in the order the user chose there, 2048 at most.
#define BATCH_LOCAL_SAVES_QUERY                                                                    \
    "xcb://localhost/query?ssort=root.sort_selected.savedata_ps3_all&cond=Ap+Ps3SaveData:"         \
    "Common.dirPath %xUserHomeDir/savedata+Ae+Ps3SaveData:Common.owner %xUserId&limit=2048"
// Room for the destination chooser's list file, for the view of the saves to choose from that the
// selection page shows, and for a list dialog's address: "xmb://localhost", the file, '#' and the
// view, for the longest view, or the query of the user's saves.
#define BATCH_FILE_BYTES 64
#define BATCH_VIEW_BYTES SAVE_BATCH_VIEW_BYTES
#define BATCH_VIEW_URI_BYTES                                                                       \
    (sizeof "xmb://localhost" - 1 + SAVE_BATCH_VIEW_FILE_BYTES - 1 + 1 + BATCH_VIEW_BYTES)
#define BATCH_URI_BYTES                                                                            \
    (BATCH_VIEW_URI_BYTES > sizeof BATCH_LOCAL_SAVES_QUERY ? BATCH_VIEW_URI_BYTES                  \
                                                           : sizeof BATCH_LOCAL_SAVES_QUERY)
// Room for an XMB command the flow hands explore_plugin, which reads it after the call.
#define BATCH_COMMAND_BYTES 40
// The id of the flow's tick, a timer on the list page (OWNS_LIST_PAGE).
#define BATCH_TICK_TIMER 0x7e
// The texture slot of the thumbnail's icon.
#define BATCH_THUMBNAIL_ICON_SLOT 0
// The planes stacked behind the thumbnail of more than one save, as the Saved Data Utility's.
#define BATCH_THUMBNAIL_STACK 5

/** What a flow does. */
enum batch_kind
{
    /** Copies the row's save: the chooser, then a refusal when the destination has the save. */
    BATCH_COPY_SAVE,
    /** Copies every save of the row's game: the chooser, then the conflict page. */
    BATCH_COPY_GAME,
    /** Copies the saves ticked on the selection page: the chooser, then the conflict page. */
    BATCH_COPY_SELECTED,
    /** Deletes the saves ticked on the selection page, after a question. */
    BATCH_DELETE_SELECTED,
    /**
     * Copies the logged-in user's saves ticked on the selection page to the cloud, after a
     * question, then the conflict page for each the cloud has.
     */
    BATCH_UPLOAD_SELECTED,
};

/** The page a flow shows. */
enum batch_step
{
    /** The selection page: the saves' list with their boxes, and the button panel. */
    BATCH_STEP_SELECT,
    /** The destination chooser. */
    BATCH_STEP_DESTINATION,
    /** The conflict page of one save. */
    BATCH_STEP_CONFLICT,
    /**
     * A dialog over the pages: the delete or the copy question, whether to cancel the copy, or the
     * refusal of a single save's copy.
     */
    BATCH_STEP_QUESTION,
};

/** A flow's state. */
typedef struct
{
    /** What the open list dialog shows and calls; explore_plugin keeps pointers into it. */
    list_dialog_source list;
    char uri[BATCH_URI_BYTES];
    /** The open list dialog's name; NULL when none is open. */
    const char *dialog;
    /** Whether the open list dialog is ready, its list built: the flow's tick touches it only then.
     */
    uint8_t dialog_ready;
    /** The save menu's view, whose pages show. */
    int view;
    enum batch_kind kind;
    enum batch_step step;
    save_batch *saves;
    /** The view of the saves to choose from the selection page shows (save_batch_view_file). */
    char select_view[BATCH_VIEW_BYTES];
    /** The selection page's row focused as it opens: the save the menu was opened on. */
    uint32_t start_row;
    /** The rows of the user's saves (BATCH_UPLOAD_SELECTED) the list has made, and their saves. */
    made_rows made;
    /**
     * The system's database's saves a copy may take (BATCH_UPLOAD_SELECTED), asked for as the
     * selection page opens (select_page.h); NULL once noted, or when it could not be asked.
     */
    struct save_query *query;

    /** The command that focuses that row, which explore_plugin reads after it is handed over. */
    char focus_command[BATCH_COMMAND_BYTES];
    /**
     * The selection page's scroll of the focused row's sub-title, and the row whose sub-title and
     * detail it shows; NULL, -1: none (row_info.h).
     */
    void *subtitle_scroll;
    int32_t info_row;
    /** The width of the row's detail, from the panel's layout; 0 until laid out. */
    float detail_width;
    /** The last focused save's sub-title and detail (row_texts.h); NULL until one was read. */
    row_texts *row_texts;
    /** The XMB's list that was faded out behind the pages; NULL when none was. */
    void *xmb_list;
    /** The dialog that draws the frame's lines, and the conflict page's message; NULL when gone. */
    void *frame;
    void *message;
    /** Whether the selection's button panel is laid out, which waits for its labels' widths. */
    uint8_t panel_placed;
    /**
     * Whether the conflict page's button column is laid out for the save it shows, which waits
     * for its labels' widths as the panel's does.
     */
    uint8_t column_placed;
    /** Whether the selection's buttons, not its list, have the input. */
    uint8_t in_panel;
    /**
     * A page of the view and its widget to get the input once the flow's tick finds the answered
     * dialog gone: a dialog that answered takes the input back to its own page after its answer's
     * handler. NULL when none is waiting.
     */
    const char *refocus_page;
    void *refocus_widget;
    /** Whether the open list dialog gets the input then, likewise. */
    uint8_t refocus_list_dialog;
    /** Set as the flow ends (batch_flow_end): a callback that still comes does nothing. */
    uint8_t ended;
    /** The widgets on the question's page while its dialog is there (batch_tick_dialog_opened). */
    int32_t dialog_widgets;
    /** The conflict page's "Apply to All". */
    uint8_t apply_to_all;
    /** The save the conflict page shows. */
    uint32_t conflict;

    /** How many of the copy's saves the destination refused as the copy started. */
    uint32_t conflicts;
    /** The list page's thumbnail of a save, and the pool its icons are made in; NULL until made. */
    void *thumbnail;
    surface_pool thumbnail_pool;
    /** The planes behind the thumbnail when it stands for more saves; NULL when not shown. */
    void *thumbnail_stack[BATCH_THUMBNAIL_STACK];
    /** The chooser's destinations in its rows' order, its list file, and the one chosen. */
    destination destinations[DESTINATIONS_MAX];
    uint32_t destination_count;
    char destination_file[BATCH_FILE_BYTES];
    destination chosen;
} batch_flow;

/**
 * Starts a flow for a batch, which is the flow's from then on.
 * @return the flow; NULL when it could not be kept, and the batch is freed
 */
batch_flow *batch_flow_start(int view, enum batch_kind kind, save_batch *saves);

/**
 * Fades the XMB's list out behind the flow's pages again: as explore_plugin's list dialog opens,
 * explore_plugin puts that list's focused item, its folder's icon, back at full alpha (its list
 * state setter 0x6b6a8, mode 0: 0x6b93c), where the system's pages show nothing.
 */
void batch_flow_hide_xmb_list(const batch_flow *flow);

/** The open flow; NULL when none is. */
batch_flow *batch_flow_open(void);

/**
 * The flow a callback was handed as its data; NULL once the flow ended, as a callback queued before
 * the end may still come (batch_flow_end).
 */
batch_flow *batch_flow_live(void *data);

/**
 * Takes away what a flow shows outside the save menu's pages: its timers and its sub-title's
 * scroll, its list dialog, its frame and message, its hints and the chooser's list file; the XMB's
 * list shows again, its category with explore_plugin's focus. The thumbnail lets go of its icon.
 */
void batch_flow_take_down(batch_flow *flow);

/** Frees the pool of the flow's thumbnail icons, once the list page that showed them is closed. */
void batch_flow_release(batch_flow *flow);

/**
 * Ends the open flow, which is taken down and released already. It stays on the heap for at least
 * one whole launcher round more (batch_ended.h): a callback of paf's job or explore_plugin's that
 * was queued before its pages and its list dialog were closed may still get it, and finds it with
 * nothing left open.
 */
void batch_flow_end(batch_flow *flow);

/** On the launcher's thread, once a round: frees the flows that ended before the last round. */
void batch_flow_free_ended(void);

/** As the console starts: forgets a flow kept from before, whose state is gone. */
void batch_flow_forget(void);

#endif
