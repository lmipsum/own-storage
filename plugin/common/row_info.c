// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88): its row focus callback empties text_select_detail,
// text_select_detail_omit and text_select_subtitle, calls 0x23288 (1, 200 ms) and sets a 1 s
// timer (id 0x1e) on page_plugin_selection, whose callback (0x25abc) first fills the detail
// (0x23f94), then stops the scroll, sets the row's sub-title, makes the page's one vsh::ScrollText
// on the first call and starts it while the list has the input (its flag 0x7c8e2, which 0x23388
// keeps). 0x23f94 lets the detail's lines go (PhText::ReleaseSurface), sizes it to the width the
// panel's layout left (0x2374c: up to the panel, at least 1) by metric 0xd03 and sets the row's
// Ps3SaveData detail; the setter (0x23e98) ticks the detail every 16.666 ms (id 0x32, 0x24290)
// until its flag 0x1000 at +0x20 is clear: then text_select_detail_omit is "..." when the box shows
// fewer lines than the detail has, else empty. 0x23288 (1) ticks the detail every 16.666 ms
// (id 0x46) until that flag is clear, then fades the three texts in over 400 ms and starts the
// scroll (0x26ea8); 0x23288 (0) stops the tick, fades the three out over the given time and stops
// the scroll. The focus-out callback kills the 1 s timer first; the page's close (0x231ec) stops
// and deletes the scroll. The sub-title and the detail are read from the row index when the timer
// comes, as the batch keeps neither (save_batch.h); the last save's are kept (row_texts.h).
#include "row_info.h"

#include <stddef.h>
#include <stdint.h>

#include "layout_metric.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"
#include "save_batch.h"
#include "vsh_types.h"
#include "vshcommon.h"
#include "vtable.h"
#include "widget_look.h"
#include "widget_text.h"

#define SUBTITLE_TEXT "text_select_subtitle"
#define DETAIL_TEXT "text_select_detail"
#define OMIT_TEXT "text_select_detail_omit"
#define OMITTED "..."
#define TEXT_PART 0
#define INFO_TIMER 0x1e
#define INFO_DELAY_MILLISECONDS 1000.0f
#define SHOW_TICK_TIMER 0x46
#define OMIT_TICK_TIMER 0x32
#define TICK_MILLISECONDS 16.666f
#define TEXT_STATE 0x20
#define TEXT_STATE_BUSY 0x1000u
#define FADE_IN_MILLISECONDS 400.0f
#define FADE_OUT_MILLISECONDS 200.0f
#define SHOWN_ALPHA 1.0f
#define HIDDEN_ALPHA 0.0f
#define DETAIL_HEIGHT_METRIC 0xd03

// The texts that fade in and out together, in the system's order.
static const char *const kTexts[] = {DETAIL_TEXT, OMIT_TEXT, SUBTITLE_TEXT};
#define TEXTS (sizeof kTexts / sizeof kTexts[0])

/** One of the page's texts; NULL, logged, when the page has none. */
static void *page_text(int view, const char *name)
{
    void *text = View_FindWidget(view, name);
    if (text == NULL)
    {
        owns_log(name);
    }
    return text;
}

/** The list page's root widget, whose timer brings the row's texts. */
static void *list_page(int view)
{
    return View_FindWidget(view, OWNS_LIST_PAGE);
}

static int text_busy(const void *text)
{
    return (object_word(text, TEXT_STATE) & TEXT_STATE_BUSY) != 0;
}

/** Fades the three texts to an alpha. */
static void fade_texts(int view, float alpha, float milliseconds)
{
    for (size_t i = 0; i < TEXTS; ++i)
    {
        void *text = page_text(view, kTexts[i]);
        if (text != NULL)
        {
            widget_fade_over(text, alpha, milliseconds);
        }
    }
}

/** The detail is still: the three texts fade in, and the scroll starts again (0x26ea8). */
static void on_show_tick(void *detail, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    const batch_flow *flow = batch_flow_live(data);
    if (flow == NULL || text_busy(detail))
    {
        return;
    }
    PhHandler_KillTimerCB(detail, SHOW_TICK_TIMER);
    fade_texts(flow->view, SHOWN_ALPHA, FADE_IN_MILLISECONDS);
    if (flow->subtitle_scroll != NULL)
    {
        ScrollText_Start(flow->subtitle_scroll);
    }
}

/** The detail is laid out: "..." follows it when its box cuts it short (0x24290). */
static void on_omit_tick(void *detail, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    const batch_flow *flow = batch_flow_live(data);
    if (flow == NULL || text_busy(detail))
    {
        return;
    }
    PhHandler_KillTimerCB(detail, OMIT_TICK_TIMER);
    void *omit = page_text(flow->view, OMIT_TEXT);
    if (omit != NULL)
    {
        const int cut = PhText_GetVisibleLines(detail) < (float)PhText_GetLineCount(detail);
        widget_set_utf8(omit, TEXT_PART, cut ? OMITTED : "");
    }
}

/** Sets the row's detail in its box (0x23f94), and checks whether it is cut short. */
static void show_detail(batch_flow *flow, const char *text)
{
    void *detail = page_text(flow->view, DETAIL_TEXT);
    if (detail == NULL)
    {
        return;
    }
    PhText_ReleaseSurface(detail);
    layout_metrics metrics;
    if (flow->detail_width != 0.0f && layout_metrics_find(&metrics, LAYOUT_SIZES))
    {
        widget_set_layout_size(detail, 0, 0, 0, flow->detail_width,
                               layout_metric(&metrics, DETAIL_HEIGHT_METRIC));
    }
    widget_set_utf8(detail, TEXT_PART, text);
    PhHandler_SetIntervalCB(detail, OMIT_TICK_TIMER, on_omit_tick, flow, TICK_MILLISECONDS);
}

/** What the row's texts are shown with: the flow, and the page whose scroll they get. */
typedef struct
{
    batch_flow *flow;
    void *page;
} info_target;

/** Shows the row's save's detail, then its sub-title, scrolling while the list has the input. */
static void show_texts(const info_target *target, const char *subtitle, const char *detail)
{
    batch_flow *flow = target->flow;
    show_detail(flow, detail);
    if (flow->subtitle_scroll != NULL)
    {
        ScrollText_Stop(flow->subtitle_scroll);
    }
    void *text = page_text(flow->view, SUBTITLE_TEXT);
    if (text == NULL)
    {
        return;
    }
    widget_set_utf8(text, TEXT_PART, subtitle);
    if (flow->subtitle_scroll == NULL)
    {
        flow->subtitle_scroll = vsh_new(SCROLL_TEXT_BYTES);
        if (flow->subtitle_scroll == NULL)
        {
            return;
        }
        ScrollText_ctor(flow->subtitle_scroll, target->page, text, 0);
    }
    if (!flow->in_panel)
    {
        ScrollText_Start(flow->subtitle_scroll);
    }
}

/**
 * A second after the focus: the row's save's texts, read from the row index now, as the batch
 * keeps none so long (save_batch.h), unless they are the last ones read (row_texts.h).
 */
static void on_info_due(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_live(data);
    if (flow == NULL || flow->info_row < 0 || (uint32_t)flow->info_row >= flow->saves->count)
    {
        return;
    }
    const row_texts *texts =
        row_texts_of(&flow->row_texts, flow->saves->saves[flow->info_row].name);
    if (texts == NULL)
    {
        owns_log("row texts not read");
        return;
    }
    const info_target target = {flow, page};
    show_texts(&target, texts->subtitle, texts->detail);
}

void row_info_show(batch_flow *flow, int shown)
{
    void *detail = page_text(flow->view, DETAIL_TEXT);
    if (detail == NULL)
    {
        return;
    }
    if (shown)
    {
        PhHandler_SetIntervalCB(detail, SHOW_TICK_TIMER, on_show_tick, flow, TICK_MILLISECONDS);
        return;
    }
    PhHandler_KillTimerCB(detail, SHOW_TICK_TIMER);
    fade_texts(flow->view, HIDDEN_ALPHA, FADE_OUT_MILLISECONDS);
    if (flow->subtitle_scroll != NULL)
    {
        ScrollText_Stop(flow->subtitle_scroll);
    }
}

/** Empties the three texts. */
static void empty_texts(int view)
{
    for (size_t i = 0; i < TEXTS; ++i)
    {
        void *text = page_text(view, kTexts[i]);
        if (text != NULL)
        {
            widget_set_utf8(text, TEXT_PART, "");
        }
    }
}

void row_info_focus_in(batch_flow *flow, int32_t row)
{
    void *page = list_page(flow->view);
    if (page == NULL)
    {
        return;
    }
    flow->info_row = row;
    empty_texts(flow->view);
    row_info_show(flow, 1);
    PhHandler_SetTimerCB(page, INFO_TIMER, on_info_due, flow, INFO_DELAY_MILLISECONDS);
}

void row_info_focus_out(batch_flow *flow)
{
    void *page = list_page(flow->view);
    if (page != NULL)
    {
        PhHandler_KillTimerCB(page, INFO_TIMER);
    }
    flow->info_row = -1;
    row_info_show(flow, 0);
}

void row_info_list_focus(const batch_flow *flow)
{
    if (flow->subtitle_scroll == NULL)
    {
        return;
    }
    if (!flow->in_panel)
    {
        ScrollText_Start(flow->subtitle_scroll);
    }
    else
    {
        ScrollText_Stop(flow->subtitle_scroll);
    }
}

void row_info_close(batch_flow *flow)
{
    void *page = list_page(flow->view);
    if (page != NULL)
    {
        PhHandler_KillTimerCB(page, INFO_TIMER);
    }
    void *detail = View_FindWidget(flow->view, DETAIL_TEXT);
    if (detail != NULL)
    {
        PhHandler_KillTimerCB(detail, SHOW_TICK_TIMER);
        PhHandler_KillTimerCB(detail, OMIT_TICK_TIMER);
    }
    // The system's texts are on a page of their own, which closes; ours stays for the chooser.
    for (size_t i = 0; i < TEXTS; ++i)
    {
        void *text = View_FindWidget(flow->view, kTexts[i]);
        if (text != NULL)
        {
            widget_set_utf8(text, TEXT_PART, "");
            widget_make_clear(text);
        }
    }
    if (flow->subtitle_scroll != NULL)
    {
        ScrollText_Stop(flow->subtitle_scroll);
        ScrollText_dtor(flow->subtitle_scroll);
        vsh_delete(flow->subtitle_scroll);
        flow->subtitle_scroll = NULL;
    }
    flow->info_row = -1;
}
