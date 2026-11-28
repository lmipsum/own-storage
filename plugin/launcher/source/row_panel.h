// SPDX-License-Identifier: GPL-3.0-or-later
// The system's info panel for the app's save rows on the XMB, as the Saved Data Utility's save rows
// have it: once the focus rests on a row, the panel shows the save's sub-title and detail, and goes
// as the focus leaves the row, the user leaves the app's lists, or a page of the save menu opens;
// under its options menu it stands aside, dimmed, as the system's does under its own. As
// the system's save rows, a save row gets the Options guide too (option_guide.h), and the app's
// lists show no texts but the focused row's. It all runs on a repeating timer in paf's job, where
// explore_plugin fills the panel for its own rows: on xmb_plugin's page, which stays while the
// XMB is up, whatever explore_plugin rebuilds.

#ifndef OWNS_ROW_PANEL_H
#define OWNS_ROW_PANEL_H

#include <stdint.h>

#include "content_info.h"
#include "explore_query.h"
#include "focus_settle.h"

/** The list the focus is on, kept while its query's URL stays. */
typedef struct
{
    char url[EXPLORE_URL_MAX];
    void *list;
    /** The rows its file has; -1 when it does not tell. */
    int32_t rows;
    /** Ticks since the list was looked up; it is looked up anew now and then. */
    uint32_t ticks;
    /** Whether the URL and the list were the same at the last tick too. */
    uint8_t steady;
} focused_list;

/** The texts of the last row the panel showed, kept while its place and the index stay. */
typedef struct
{
    char url[EXPLORE_URL_MAX];
    int32_t index;
    int64_t index_time;
    /** The row's record, split (row_record_split), on the VSH's heap; NULL when none is kept. */
    char *record;
    const char *subtitle;
    const char *detail;
} kept_texts;

/** The panel's state. */
typedef struct
{
    /** xmb_plugin's page the timer was armed on; the launcher thread's alone. */
    void *armed_page;
    /** How many times the timer was armed; the launcher thread writes it before it arms one. */
    uint32_t armings;
    /**
     * The rest is the timer's own once armed. The arming its state was made for: a timer of a new
     * arming starts the state anew, but for the panel.
     */
    uint32_t started_arming;
    /** The panel, made when first shown; NULL before. */
    void *info;
    content_info_pages info_pages;
    focus_settle focus;
    focused_list focused;
    kept_texts texts;
    /** Whether the panel shows for the focused row. */
    uint8_t shown;
    /** Whether the shown panel stands aside, dimmed, for the options menu over its row. */
    uint8_t in_menu;
    /** Whether the option guide was asked for the focused row. */
    uint8_t guided;
} row_panel;

/** A state that shows for no row, before the timer is armed. */
void row_panel_init(row_panel *panel);

/**
 * From the launcher's thread: arms the timer once on xmb_plugin's page, and anew only when the page
 * has none, as an old page's timer went with it. Arming is all the thread does with the page, as
 * cancel_hint.c arms its own: the timer starts its state anew in paf's job, but for the panel,
 * which it deletes once its pages are gone. The state must stay as long as the page may.
 */
void row_panel_round(row_panel *panel);

#endif
