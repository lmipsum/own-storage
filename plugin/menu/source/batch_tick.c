// SPDX-License-Identifier: GPL-3.0-or-later
#include "batch_tick.h"

#include <stddef.h>

#include "conflict_tick.h"
#include "list_dialog.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"
#include "select_tick.h"
#include "widget_tree.h"

// Often enough that a row's box comes with the row, as the list scrolls.
#define TICK_MILLISECONDS 100.0f
// explore_plugin's focus mode for a widget that gets the input.
#define REFOCUS_MODE 2

/** The widgets on the question's page; 0 without the page. */
static int32_t dialog_page_widgets(int view)
{
    void *page = View_FindWidget(view, OWNS_DIALOG_PAGE);
    return page != NULL ? widget_child_count(page) : 0;
}

/**
 * Whether the question's dialog is gone: a dialog that answered goes by itself after its answer's
 * handler, fading out, and the input comes back to its page then. The page keeps a widget of its
 * own, so the dialog is gone once the page has fewer widgets than while it was there.
 */
static int dialog_gone(const batch_flow *flow)
{
    return dialog_page_widgets(flow->view) < flow->dialog_widgets;
}

/** Gives the waiting page and widget, or the list dialog, the input once the dialog is gone. */
static void refocus(batch_flow *flow)
{
    if ((!flow->refocus_list_dialog && flow->refocus_page == NULL) || !dialog_gone(flow))
    {
        return;
    }
    if (flow->refocus_list_dialog)
    {
        list_dialog_refocus();
        flow->refocus_list_dialog = 0;
    }
    if (flow->refocus_page == NULL)
    {
        return;
    }
    View_Activate(flow->view);
    View_PageActivateByName(flow->view, flow->refocus_page);
    if (flow->refocus_widget != NULL)
    {
        PhWidget_SetFocus(flow->refocus_widget, NULL, REFOCUS_MODE);
    }
    flow->refocus_page = NULL;
    flow->refocus_widget = NULL;
}

/** One tick of the flow, in paf's job. */
static void on_tick(void *page, void *untraced, void *untraced_too, void *data)
{
    (void)page;
    (void)untraced;
    (void)untraced_too;
    batch_flow *flow = batch_flow_live(data);
    if (flow == NULL)
    {
        return;
    }
    refocus(flow);
    select_tick(flow);
    conflict_tick(flow);
}

void batch_tick_dialog_opened(batch_flow *flow)
{
    flow->dialog_widgets = dialog_page_widgets(flow->view);
}

void batch_tick_start(batch_flow *flow)
{
    void *page = View_FindWidget(flow->view, OWNS_LIST_PAGE);
    if (page == NULL)
    {
        owns_log("no list page for the tick");
        return;
    }
    PhHandler_SetIntervalCB(page, BATCH_TICK_TIMER, on_tick, flow, TICK_MILLISECONDS);
}
