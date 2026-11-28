// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) lays its button panel out once its labels are measured
// (0x2374c): the panel at x = half the screen's width (metric 9) - half of a button's padding
// (metric 0x1cc) and the widest label - metric 0xd0d, y = metric 0x1c7, anchored by 3; each button
// as wide as the widest label (metrics 0x1cc, 0x101cd, 0x10000); then each placed by its index
// (0x24e94: metrics 0x101ca, 0x1c01cb, 0x10000, a row further per index) with style 0x22 on its
// parts 0, 2 and 3. The focused row's detail is as wide as the room left of the panel, from its
// texts' x (metric 0xcff), at least 1 (kept at 0x7c8f4 for 0x23f94).
#include "select_tick.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_flow.h"
#include "check_box.h"
#include "layout_metric.h"
#include "list_dialog.h"
#include "owns_text.h"
#include "paf.h"
#include "select_page.h"
#include "widget_look.h"
#include "widget_text.h"
#include "xmb_focus.h"
#include "xmb_list.h"

#define PANEL_PLANE "plane_src_cmdbtn"
#define METRIC_SCREEN_WIDTH 9
#define METRIC_BUTTON_PADDING 0x1cc
#define METRIC_PANEL_MARGIN 0xd0d
#define METRIC_PANEL_Y 0x1c7
#define METRIC_INFO_X 0xcff
#define DETAIL_WIDTH_LEAST 1.0f
#define PANEL_ANCHOR 3
#define BUTTON_SIZE_X 0x1cc
#define BUTTON_SIZE_Y 0x101cd
#define BUTTON_SIZE_Z 0x10000
#define BUTTON_POSITION_X 0x101ca
#define BUTTON_POSITION_Y 0x1c01cb
#define BUTTON_POSITION_Z 0x10000
#define BUTTON_STYLE 0x22
// The focused row's line, as the app's rows show a save's date and size.
#define LINE_SEPARATOR "   "
#define LINE_BYTES 96

// The panel's buttons in the order of the index ps3_savedata_plugin places them by.
static const char *const kButtonsByIndex[] = {"cmdbtn_decide_src", "cmdbtn_deselect_all",
                                              "cmdbtn_select_all"};
#define BUTTONS (sizeof kButtonsByIndex / sizeof kButtonsByIndex[0])
static const int kStyledParts[] = {0, 2, 3};

/**
 * Lays the panel out as ps3_savedata_plugin does, and notes the room it leaves the row's detail.
 * @return 0 while its labels are not laid out yet; 1 once done, or when it cannot be
 */
static int lay_out_panel(batch_flow *flow)
{
    const int view = flow->view;
    void *buttons[BUTTONS];
    for (size_t i = 0; i < BUTTONS; ++i)
    {
        buttons[i] = View_FindWidget(view, kButtonsByIndex[i]);
        if (buttons[i] == NULL)
        {
            return 1;
        }
    }
    const float widest = widget_widest_label(buttons, BUTTONS);
    if (widest <= 0.0f)
    {
        return 0;
    }
    layout_metrics metrics;
    void *panel = View_FindWidget(view, PANEL_PLANE);
    if (panel == NULL || !layout_metrics_find(&metrics, LAYOUT_SIZES))
    {
        return 1;
    }
    const float half_panel = (layout_metric(&metrics, METRIC_BUTTON_PADDING) + widest) * 0.5f;
    const float x = layout_metric(&metrics, METRIC_SCREEN_WIDTH) * 0.5f - half_panel -
                    layout_metric(&metrics, METRIC_PANEL_MARGIN);
    const float detail_width = x - half_panel - layout_metric(&metrics, METRIC_INFO_X);
    flow->detail_width = detail_width < 0.0f ? DETAIL_WIDTH_LEAST : detail_width;
    widget_set_layout_position(panel, 0, 0, PANEL_ANCHOR, x,
                               layout_metric(&metrics, METRIC_PANEL_Y));
    for (size_t i = 0; i < BUTTONS; ++i)
    {
        widget_set_layout_size(buttons[i], BUTTON_SIZE_X, BUTTON_SIZE_Y, BUTTON_SIZE_Z, widest,
                               0.0f);
        widget_set_layout_position(buttons[i], BUTTON_POSITION_X, BUTTON_POSITION_Y,
                                   BUTTON_POSITION_Z, 0.0f, -(float)i);
        for (size_t p = 0; p < sizeof kStyledParts / sizeof kStyledParts[0]; ++p)
        {
            widget_set_part_style(buttons[i], kStyledParts[p], BUTTON_STYLE, 1);
        }
    }
    return 1;
}

/** Sets the focused row's date and size line to its save's, unless it shows them already. */
static void show_focused_line(void *list, const save_batch *saves)
{
    const int32_t row = xmb_list_focused_index(list);
    void *item = xmb_list_item(list, row);
    if (item == NULL || (uint32_t)row >= saves->count)
    {
        return;
    }
    char line[LINE_BYTES];
    size_t length = owns_text_append(line, 0, sizeof line, saves->saves[row].updated);
    length = owns_text_append(line, length, sizeof line, LINE_SEPARATOR);
    length = owns_text_append(line, length, sizeof line, saves->saves[row].size);
    char shown[LINE_BYTES];
    const size_t shown_length = xmb_item_text(item, ITEM_INFO_PART, shown, sizeof shown);
    size_t same = 0;
    while (same < length && same < shown_length && line[same] == shown[same])
    {
        ++same;
    }
    if (same != length || shown_length != length)
    {
        widget_set_utf8(item, ITEM_INFO_PART, line);
    }
}

void select_tick(batch_flow *flow)
{
    void *list = flow->step == BATCH_STEP_SELECT && flow->dialog_ready
                     ? list_dialog_list(BATCH_SELECT_DIALOG)
                     : NULL;
    if (list == NULL)
    {
        return;
    }
    if (!flow->panel_placed)
    {
        flow->panel_placed = (uint8_t)lay_out_panel(flow);
    }
    select_page_note_query(flow);
    select_page_note_rows(flow, list);
    uint32_t first = 0;
    uint32_t end = 0;
    select_page_rows_made(flow, list, &first, &end);
    for (uint32_t row = first; row < end; ++row)
    {
        void *item = xmb_list_item(list, (int32_t)row);
        const int selected = item != NULL ? select_page_row_selected(flow, row, item) : -1;
        if (selected >= 0)
        {
            check_box_ensure(item, selected);
        }
    }
    // The system's rows of the user's saves show their date and size themselves.
    if (flow->kind != BATCH_UPLOAD_SELECTED)
    {
        show_focused_line(list, flow->saves);
    }
}
