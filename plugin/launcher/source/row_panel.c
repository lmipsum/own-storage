// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.88), as a save row gets the focus (its savedata delegate, 0x11e93c): Home on
// the panel over 200 ms; the sub-title and the detail on the panel's parts 3 and 2; the images
// cleared; Show over 200 ms. As the row loses it (0x11e7d0): Hide over 100 ms. The rest before it
// starts is the XMB's own: 0.47 s, measured. As its options menu opens over the row (0x11c5f8):
// Menu over 200 ms, which moves the panel aside, dimmed; as it closes, the row takes the focus
// again, which brings the panel back as above. The row's own texts, its title and its stored time
// and size, are the app's (XmbLists). explore_plugin's open list is found from its query's URL; the
// widget walk that finds the list's widget runs only when the URL changes, and now and then.
#include "row_panel.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/systime.h>

#include "focused_row.h"
#include "list_files.h"
#include "list_row_key.h"
#include "menu_view.h"
#include "option_guide.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "paf.h"
#include "row_record.h"
#include "vsh_types.h"
#include "vshmain_ext.h"
#include "xmb_list.h"
#include "xmb_view.h"

#define ROW_PANEL_TIMER 0x6f776e01
#define TIMER_VIEW "xmb_plugin"
#define TIMER_PAGE "page_xmb"
// Three frames: the panel follows the focus within 50 ms.
#define TICK_MILLISECONDS 50.0f
// The system's rest of 0.47 s, less about half of the up to 50 ms the tick adds to it.
#define SETTLE_MICROSECONDS 450000u
#define HOME_MILLISECONDS 200.0f
#define SHOW_MILLISECONDS 200.0f
#define HIDE_MILLISECONDS 100.0f
#define MENU_MILLISECONDS 200.0f
// The list's widget is looked up anew every second, should explore_plugin rebuild it in place.
#define LIST_LOOKUP_TICKS 20u

/** Whether two NUL-ended texts are the same. */
static int same_text(const char *a, const char *b)
{
    for (; *a != '\0' && *a == *b; ++a, ++b)
    {
    }
    return *a == *b;
}

/** Frees the kept texts. */
static void forget_texts(kept_texts *texts)
{
    if (texts->record != NULL)
    {
        vsh_delete(texts->record);
    }
    const kept_texts none = {"", -1, 0, NULL, NULL, NULL};
    *texts = none;
}

void row_panel_init(row_panel *panel)
{
    const row_panel none = {NULL,
                            0,
                            0,
                            NULL,
                            {NULL, NULL},
                            {{NULL, NULL, 0, 0}, 0, 0},
                            {"", NULL, -1, 0, 0},
                            {"", -1, 0, NULL, NULL, NULL},
                            0,
                            0,
                            0};
    *panel = none;
}

/**
 * Which of the app's lists the user is on, while the save menu's view is not up.
 * @param url receives the list's URL; EXPLORE_URL_MAX bytes
 * @return LIST_FILE_NONE when none
 */
static enum list_file app_list(char *url)
{
    explore_url query;
    if (menu_view_loaded() || !explore_query_url(&query))
    {
        return LIST_FILE_NONE;
    }
    explore_url_copy(&query, url);
    size_t at = 0;
    size_t length = 0;
    return list_file_in_url(url, &at, &length);
}

/**
 * Whether one of the app's lists holds saves: a game's folder, opened from its row ("#<view>.<row
 * key>") or of the games' file, or all saves in one list.
 */
static int lists_saves(const char *url, enum list_file file)
{
    const char *view = url;
    while (*view != '\0' && *view != '#')
    {
        ++view;
    }
    while (*view != '\0' && *view != '.')
    {
        ++view;
    }
    if (*view == '.' || file == LIST_FILE_GAMES)
    {
        return 1;
    }
    if (file != LIST_FILE_SAVES)
    {
        return 0;
    }
    size_t at = 0;
    size_t length = 0;
    list_file_in_url(url, &at, &length);
    xmb_view shown = list_file_view(url + at, length);
    // The file of the list's own name holds the view the app wrote last, which it keeps.
    if (shown.group == XMB_VIEW_UNKNOWN)
    {
        shown = xmb_view_read();
    }
    return shown.group != XMB_VIEW_BY_TITLE;
}

/**
 * Asks for the option guide of a save row the focus moved to, or drops the one asked for when the
 * focus moved on within the app's lists, or the save menu's view came up. Leaving the app's lists
 * needs nothing: explore_plugin asks xmb_plugin anew for every row the focus moves to, its text or
 * an empty one, which takes the place of the one asked for here (measured); an empty text sent
 * then could drop the guide it asked for its own row.
 * @param on_app_lists whether the user is still on the app's lists or the save menu's view
 */
static void guide(row_panel *panel, int save_row, int on_app_lists)
{
    if (save_row || (panel->guided && on_app_lists))
    {
        option_guide_ask(save_row);
    }
    panel->guided = (uint8_t)save_row;
}

/** Hides the panel, when it shows. */
static void hide(row_panel *panel)
{
    if (panel->shown)
    {
        ContentInfo_Hide(panel->info, HIDE_MILLISECONDS, 0.0f);
        panel->shown = 0;
        panel->in_menu = 0;
    }
}

/** When the row index was last written; 0 when it is not there. */
static int64_t index_time(void)
{
    CellFsStat status;
    return cellFsStat(OWNS_ROWS_FILE, &status) == 0 ? (int64_t)status.st_mtime : 0;
}

/**
 * Keeps the save texts of the focused row: the ones kept when they are of the same place and index,
 * else read anew, the list's file and the index once each, timed.
 * @return 0 when the row is no save of the index
 */
static int read_texts(kept_texts *texts, const focused_list *focused, void *item)
{
    const int32_t index = xmb_list_focused_index(focused->list);
    const int64_t written = index_time();
    if (texts->record != NULL && texts->index == index && texts->index_time == written &&
        same_text(texts->url, focused->url))
    {
        return 1;
    }
    forget_texts(texts);
    const uint64_t started = (uint64_t)sysGetSystemTime();
    char *record = focused_row_find(focused->list, item);
    owns_log_value("row texts read in ms",
                   (uint32_t)(((uint64_t)sysGetSystemTime() - started) / 1000u));
    if (record == NULL)
    {
        return 0;
    }
    const char *fields[ROW_FIELDS_MAX];
    const int count = row_record_split(record, fields, ROW_FIELDS_MAX);
    if (fields[ROW_FIELD_KIND][0] != ROW_RECORD_SAVE || !row_record_valid(ROW_RECORD_SAVE, count))
    {
        vsh_delete(record);
        return 0;
    }
    owns_text_append(texts->url, 0, sizeof texts->url, focused->url);
    texts->index = index;
    texts->index_time = written;
    texts->record = record;
    texts->subtitle = fields[ROW_FIELD_SUBTITLE];
    texts->detail = fields[ROW_FIELD_DETAIL];
    return 1;
}

/** Shows the panel for the focused row, when it is one of the app's save rows. */
static void show(row_panel *panel, void *item)
{
    if (panel->info == NULL)
    {
        panel->info = content_info_new(&panel->info_pages);
    }
    void *info = panel->info;
    if (info == NULL || !read_texts(&panel->texts, &panel->focused, item))
    {
        return;
    }
    ContentInfo_Home(info, HOME_MILLISECONDS, 0.0f);
    content_info_set_utf8(info, CONTENT_INFO_SUBTITLE_PART, panel->texts.subtitle);
    content_info_set_utf8(info, CONTENT_INFO_DETAIL_PART, panel->texts.detail);
    content_info_clear_images(info);
    ContentInfo_Show(info, SHOW_MILLISECONDS, 0.0f);
    panel->shown = 1;
}

/**
 * Follows the list the app's query names: its widget looked up as the URL changes and now and
 * then, and its rows read from its file then.
 * @return whether the list's widget agrees with the query: the same as a tick ago, with as many
 *         rows as its file has; explore_plugin may be between the two in an animation
 */
static int follow_list(focused_list *focused, const char *url)
{
    if (!same_text(url, focused->url) || ++focused->ticks >= LIST_LOOKUP_TICKS)
    {
        void *const list = xmb_focused_list();
        focused->steady = same_text(url, focused->url) && list == focused->list;
        owns_text_append(focused->url, 0, sizeof focused->url, url);
        focused->list = list;
        focused->rows = list_row_count(url);
        focused->ticks = 0;
    }
    else
    {
        focused->steady = 1;
    }
    return focused->steady && focused->list != NULL &&
           xmb_list_item_count(focused->list) == focused->rows;
}

/** Drops the list followed. */
static void forget_list(focused_list *focused)
{
    focused->url[0] = '\0';
    focused->list = NULL;
    focused->steady = 0;
}

/**
 * The panel under the save menu: aside, dimmed, while its options menu alone is up over the row;
 * gone once one of its pages opens; back in its place as the menu closes without one. The focus
 * stays as it was under the menu.
 * @return whether the menu has the panel, so the focus is not followed
 */
static int follow_menu(row_panel *panel)
{
    if (!menu_view_loaded())
    {
        if (panel->in_menu)
        {
            // As the row takes the focus back: the panel, the other rows' texts and the guide as
            // the row first had them.
            ContentInfo_Home(panel->info, HOME_MILLISECONDS, 0.0f);
            ContentInfo_Show(panel->info, SHOW_MILLISECONDS, 0.0f);
            panel->in_menu = 0;
            if (panel->focused.list != NULL)
            {
                PhXmList_SetOtherLabelAlpha(panel->focused.list, 0.0f, 0.0f, 0.0f);
            }
            guide(panel, 1, 1);
            return 1;
        }
        return 0;
    }
    if (menu_view_page_open())
    {
        hide(panel);
        return 0;
    }
    if (panel->shown && !panel->in_menu)
    {
        ContentInfo_Menu(panel->info, MENU_MILLISECONDS, 0.0f);
        panel->in_menu = 1;
        guide(panel, 0, 1);
    }
    return panel->in_menu;
}

/** In paf's job: follows the focus. */
static void on_tick(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)page;
    (void)untraced;
    (void)untraced_too;
    row_panel *panel = (row_panel *)data;
    // The first tick of a new arming: what the state followed was on the page before. The panel
    // stays, and the launcher thread's words are left to it.
    if (panel->started_arming != panel->armings)
    {
        row_panel fresh;
        row_panel_init(&fresh);
        forget_texts(&panel->texts);
        panel->focus = fresh.focus;
        panel->focused = fresh.focused;
        panel->texts = fresh.texts;
        panel->shown = fresh.shown;
        panel->in_menu = fresh.in_menu;
        panel->guided = fresh.guided;
        panel->started_arming = panel->armings;
    }
    // A rebuilt or gone page took the panel's widgets with it: they are not hidden or deleted.
    if (panel->info != NULL && !content_info_pages_kept(&panel->info_pages))
    {
        content_info_delete(panel->info, 0);
        panel->info = NULL;
        panel->shown = 0;
        panel->in_menu = 0;
        owns_log("row panel's pages gone");
    }
    if (follow_menu(panel))
    {
        return;
    }
    char url[EXPLORE_URL_MAX];
    const enum list_file file = app_list(url);
    focus_place place = {NULL, NULL, 0, 0};
    if (file != LIST_FILE_NONE)
    {
        if (!follow_list(&panel->focused, url))
        {
            owns_log_value("list not steady, rows", (uint32_t)panel->focused.rows);
            return;
        }
        void *list = panel->focused.list;
        place.list = list;
        place.index = xmb_list_focused_index(list);
        place.rows = xmb_list_item_count(list);
        place.item = xmb_list_item(list, place.index);
    }
    else
    {
        forget_list(&panel->focused);
    }
    switch (
        focus_settle_step(&panel->focus, &place, (uint64_t)sysGetSystemTime(), SETTLE_MICROSECONDS))
    {
    case FOCUS_MOVED:
        hide(panel);
        // As the system's save lists, at every level: no texts but the focused row's.
        if (place.list != NULL)
        {
            PhXmList_SetOtherLabelAlpha(panel->focused.list, 0.0f, 0.0f, 0.0f);
        }
        guide(panel, place.item != NULL && lists_saves(url, file),
              file != LIST_FILE_NONE || menu_view_loaded());
        break;
    case FOCUS_SETTLED:
        show(panel, (void *)place.item);
        break;
    default:
        break;
    }
}

void row_panel_round(row_panel *panel)
{
    const int view = View_Find(TIMER_VIEW);
    void *page = view != 0 ? View_PageRoot(view, TIMER_PAGE) : NULL;
    // The page keeps the timer while it lives; a page made anew, even where the old one was, has
    // none.
    if (page == NULL || (page == panel->armed_page && PhHandler_IsTimerCB(page, ROW_PANEL_TIMER)))
    {
        return;
    }
    // A new page: the old one's timer went with it; the new one starts the state anew.
    panel->armed_page = page;
    ++panel->armings;
    PhHandler_SetIntervalCB(page, ROW_PANEL_TIMER, on_tick, panel, TICK_MILLISECONDS);
    owns_log("row panel timer armed");
}
