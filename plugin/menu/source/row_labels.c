// SPDX-License-Identifier: GPL-3.0-or-later
// A PhList row's label is part 0xc8 of row (index << 16), as explore_plugin's Menu sets it; the
// list's SetText passes it to that row. The labels are explore_plugin's own for its saved data
// (explore_plugin_full.rco, 4.82/4.88) where it has them. A first-level row that opens a submenu
// has its arrow, part 0xc9, as explore_plugin's Menu::cbScrollIn (0x5e37c) gives it: hidden for
// every row first, then, where the row has a submenu, shown at the metrics' x (0x47c less 0x4c0)
// and its own y, with xmb_plugin's tex_arrow_right.
#include "row_labels.h"

#include <stddef.h>
#include <stdint.h>

#include "layout_metric.h"
#include "menu_text.h"
#include "owns_log.h"
#include "paf.h"
#include "widget_look.h"
#include "widget_text.h"
#include "xmb_view.h"

#define ROW_LABEL_PART 0xc8
#define ROW_ARROW_PART 0xc9
#define ARROW_RIGHT_METRIC 0x47c
#define ARROW_INSET_METRIC 0x4c0
// The timer explore_plugin stops right after it places the arrow.
#define ARROW_MOVE_TIMER 0x1000001
#define ROW_PART_SHIFT 16

static const menu_label kActionLabels[MENU_ACTIONS] = {
    [MENU_ACTION_COPY] = {"msg_copy", 1},
    [MENU_ACTION_DELETE] = {"msg_del", 1},
    [MENU_ACTION_INFO] = {"msg_info", 1},
    [MENU_ACTION_DELETE_MULTIPLE] = {"msg_del_plural", 1},
    [MENU_ACTION_COPY_MULTIPLE] = {"msg_copy_plural", 1},
};

// "_with_icon" carries the mark of a row that opens a submenu.
static const menu_label kSectionLabels[MENU_SECTIONS] = {
    [MENU_SECTION_SORT] = {"msg_sort", 1},
    [MENU_SECTION_GROUP] = {"msg_folder_class_with_icon", 1},
};

// In XMB_VIEW_SORT_LETTERS' and XMB_VIEW_GROUP_LETTERS' order.
static const menu_label kSortLabels[] = {
    {"msg_updated_date_r", 1},
    {"msg_title_f", 1},
};
static const menu_label kGroupLabels[] = {
    {"msg_title_folder", 1},
    {"msg_all", 1},
};

_Static_assert(sizeof kSortLabels / sizeof kSortLabels[0] == XMB_VIEW_SORTS, "a label a sort");
_Static_assert(sizeof kGroupLabels / sizeof kGroupLabels[0] == XMB_VIEW_GROUPS, "a label a group");

/** A row's label; NULL when the list has no such row. */
static const menu_label *row_label(uint32_t level, int upper, enum menu_section section,
                                   const menu_head *head, uint32_t row)
{
    if (level == 0)
    {
        const menu_row at = menu_row_at(head, upper ? MENU_LIST_UPPER : MENU_LIST_LOWER, row);
        if (at.section != MENU_SECTIONS)
        {
            return &kSectionLabels[at.section];
        }
        return at.action != MENU_ACTIONS ? &kActionLabels[at.action] : NULL;
    }
    if (!upper || row >= (uint32_t)menu_choice_count(section))
    {
        return NULL;
    }
    return section == MENU_SECTION_SORT ? &kSortLabels[row] : &kGroupLabels[row];
}

/** Shows a first-level row's arrow where the row opens a submenu, and hides it elsewhere. */
static void set_arrow(void *list, uint32_t row, int submenu)
{
    void *arrow = PhList_GetPartsWidget(list, (int)((row << ROW_PART_SHIFT) | ROW_ARROW_PART));
    if (arrow == NULL)
    {
        return;
    }
    widget_set_shown(arrow, submenu);
    layout_metrics metrics;
    if (!submenu || !layout_metrics_find(&metrics, LAYOUT_SIZES))
    {
        return;
    }
    const float origin[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
    float position[4] __attribute__((aligned(16)));
    PhWidget_GetPos(position, arrow, NULL, origin);
    position[0] =
        layout_metric(&metrics, ARROW_RIGHT_METRIC) - layout_metric(&metrics, ARROW_INSET_METRIC);
    PhWidget_SetPos_ontimer(arrow, position, NULL);
    PhHandler_KillTimerCB(arrow, ARROW_MOVE_TIMER);
    if (!widget_set_plugin_texture(arrow, "xmb_plugin", "tex_arrow_right", 0))
    {
        owns_log("no submenu arrow");
    }
}

void row_labels_set(void *list, uint32_t level, int upper, enum menu_section section,
                    const menu_head *head, uint32_t row)
{
    if (level == 0)
    {
        const menu_row at = menu_row_at(head, upper ? MENU_LIST_UPPER : MENU_LIST_LOWER, row);
        set_arrow(list, row, at.section != MENU_SECTIONS);
    }
    const menu_label *label = row_label(level, upper, section, head, row);
    const unsigned short *text = label != NULL ? menu_text(label) : NULL;
    if (text == NULL)
    {
        owns_log_value("no label for row", row);
        return;
    }
    widget_set_text(list, (int)((row << 16) | ROW_LABEL_PART), text);
}
