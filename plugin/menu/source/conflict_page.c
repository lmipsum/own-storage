// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) shows a conflict over its selection page, whose thumbnail and
// texts show the save: the message in a vsh::MessageDialog without buttons, type 0x11 and icon 0xb
// (its 0x12750), and the page's buttons, each placed by its index (0x13b98: style 0x12 set to 1,
// part 1's style 0x31 cleared, the position (0x10000, 0x680000, 0) moved down a row per index).
// For a refusal it hides "Overwrite and Save" and labels "Do Not Save" with the system's "OK"
// (0x12394); else its message names where the save goes (msg_same_savedata_with_username,
// 0x12640): for a copy to the cloud, ours is CLOUD_STORAGE_NAME. Each time it shows a save
// (0x12024) it fades the buttons' column in over 200 ms (paf's FadeIn), focuses Do Not Save (OK),
// and shows "Apply to All" unless this is the copy's last selected save or only one save conflicts
// (0x12208, show_apply_to_all); Down moves to the box only while it shows (0x180a4), Up to
// "Overwrite and Save" only while it shows (0x181d0).
// Its "Apply to All" box is check_box_add_to_button's; the buttons glow while focused. The flow's
// tick places the column once its labels are measured (conflict_tick.h).
#include "conflict_page.h"

#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "button_hints.h"
#include "check_box.h"
#include "cloud_storage_name.h"
#include "copy_conflict.h"
#include "layout_metric.h"
#include "list_page.h"
#include "menu_text.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"
#include "question_dialog.h"
#include "utf8.h"
#include "vshcommon.h"
#include "widget_look.h"
#include "widget_text.h"

#define OVERWRITE_BUTTON "cmdbtn_overwrite"
#define OK_BUTTON "cmdbtn_nosave"
#define APPLY_BUTTON "cmdbtn_chk_applyall"
#define BUTTON_PLANE "plane_cnf_cmdbtn"
// The buttons' rows: Overwrite and Save, Do Not Save (OK for a refusal), Apply to All.
#define OVERWRITE_ROW 0
#define OK_ROW 1
#define APPLY_ROW 2
#define TEXT_PART 0
#define FOCUS_MODE 2
// The mode ps3_savedata_plugin moves the focus up or down to a shown button with.
#define FOCUS_MOVE_MODE 1
#define GLOW_ANIMATED 1
#define MESSAGE_TYPE 0x11
#define MESSAGE_ICON 0xb
#define MESSAGE_LAST 0x64
#define MESSAGE_UNITS 256
// ps3_savedata_plugin opens the message with an offset (its 0x126d8): layout word 0x1c0000
// counted -4 times, which the dialog adds under its text when it is above 0 (vsh.self 0x389dc4,
// 0x386e94), lifting the text by half of it.
#define MESSAGE_OFFSET_WORD 0x1c0000u
#define MESSAGE_OFFSET_COUNT (-4.0f)
#define BUTTON_STYLE 0x12
#define BUTTON_STYLE_VALUE 1
#define BUTTON_PART 1
#define BUTTON_PART_STYLE 0x31
#define BUTTON_X_METRIC 0x10000
#define BUTTON_Y_METRIC 0x680000

static const menu_label kRefusal = {"msg_error_same_savedata_cannot_copy", 0};
static const menu_label kSameName = {"msg_same_savedata_with_username", 0};

static const menu_label kOverwrite = {"msg_overwrite_save", 0};
static const menu_label kDoNotSave = {"msg_save_no", 0};
static const menu_label kApplyToAll = {"msg_apply_all", 1};

/**
 * Whether the destination takes a save over one of its name, as the system's Online Storage does:
 * ours only for a copy of the user's saves to the cloud.
 */
static int overwrites(const batch_flow *flow)
{
    return flow->chosen.kind == DESTINATION_CLOUD;
}

/** Places a button in its column by its index, as ps3_savedata_plugin does. */
static void place_button(void *button, int index)
{
    widget_set_style(button, BUTTON_STYLE, BUTTON_STYLE_VALUE);
    widget_set_part_style(button, BUTTON_PART, BUTTON_PART_STYLE, 0);
    widget_set_layout_position(button, BUTTON_X_METRIC, BUTTON_Y_METRIC, 0, 0.0f, -(float)index);
}

/**
 * The message top right, on the conflict page as ps3_savedata_plugin opens it (on its page
 * widget's +0xdc, which is the page itself, measured); NULL when it did not open.
 */
static void *open_message(const batch_flow *flow)
{
    void *page = View_FindWidget(flow->view, OWNS_CONFLICT_PAGE);
    unsigned short units[MESSAGE_UNITS];
    if (overwrites(flow))
    {
        // A UTF-8 name has no more UTF-16 units than bytes.
        static const char kCloud[] = CLOUD_STORAGE_NAME;
        unsigned short cloud[sizeof kCloud];
        size_t length = 0;
        for (size_t at = 0; at < sizeof kCloud - 1;)
        {
            length = utf16_put(cloud, length, sizeof cloud / sizeof cloud[0],
                               utf8_next(kCloud, sizeof kCloud - 1, &at));
        }
        cloud[length] = 0;
        menu_text_with_value(&kSameName, cloud, units, MESSAGE_UNITS);
    }
    else
    {
        menu_text_with_value(&kRefusal, NULL, units, MESSAGE_UNITS);
    }
    if (page == NULL || units[0] == 0)
    {
        return NULL;
    }
    const vsh_wstring string = question_dialog_text(units);
    return MessageDialog_OpenAt(page, &string, MESSAGE_TYPE, NULL, MESSAGE_ICON, 0, NULL,
                                layout_word(MESSAGE_OFFSET_WORD, MESSAGE_OFFSET_COUNT), 0,
                                MESSAGE_LAST);
}

/** Sets a button's label, when it has one. */
static void set_label(void *button, const unsigned short *label)
{
    if (label != NULL)
    {
        widget_set_text(button, TEXT_PART, label);
    }
}

/**
 * Opens the page with its buttons as the destination has them, each in the system's row: a
 * refusal's OK, or Overwrite and Save and Do Not Save; 0 if not.
 */
static int open_page(const batch_flow *flow)
{
    const int view = flow->view;
    View_PageOpen(view, OWNS_CONFLICT_PAGE, 0, 0, -1, 0, 0);
    void *overwrite = View_FindWidget(view, OVERWRITE_BUTTON);
    void *ok = View_FindWidget(view, OK_BUTTON);
    void *apply = View_FindWidget(view, APPLY_BUTTON);
    if (overwrite == NULL || ok == NULL || apply == NULL)
    {
        owns_log("conflict page not built");
        return 0;
    }
    widget_set_shown(overwrite, overwrites(flow));
    if (overwrites(flow))
    {
        set_label(overwrite, menu_text(&kOverwrite));
        set_label(ok, menu_text(&kDoNotSave));
        place_button(overwrite, OVERWRITE_ROW);
    }
    else
    {
        const int system = View_Find("system_plugin");
        set_label(ok, system != 0 ? View_GetString(system, "msg_ok") : NULL);
    }
    set_label(apply, menu_text(&kApplyToAll));
    check_box_add_to_button(apply);
    // A hidden button keeps its row, as in the system's page.
    place_button(ok, OK_ROW);
    place_button(apply, APPLY_ROW);
    return 1;
}

/**
 * Shows the page's message, buttons and save, or hides them for a question over the page, as the
 * system's question whether to cancel the copy shows alone.
 */
static void show_contents(batch_flow *flow, int shown)
{
    void *plane = View_FindWidget(flow->view, BUTTON_PLANE);
    if (plane != NULL && shown)
    {
        widget_fade_in(plane);
    }
    else if (plane != NULL)
    {
        widget_set_shown(plane, 0);
    }
    if (!shown && flow->message != NULL)
    {
        MessageDialog_HideDelete(flow->message);
        flow->message = NULL;
    }
    else if (shown && flow->message == NULL)
    {
        flow->message = open_message(flow);
    }
    list_page_show_save(flow, shown ? &flow->saves->saves[flow->conflict] : NULL);
    button_hints_show(shown ? BACK_HINT_CANCEL : BACK_HINT_BACK);
}

int conflict_page_show(batch_flow *flow)
{
    if (flow->step != BATCH_STEP_CONFLICT && !open_page(flow))
    {
        return 0;
    }
    conflict_page_resume(flow);
    return 1;
}

void conflict_page_hide(batch_flow *flow)
{
    show_contents(flow, 0);
}

/**
 * Shows "Apply to All" as the system's conflict page does (0x121f0..0x12228): hidden for the
 * copy's last save, and whenever the destination refused only one of its saves as the copy
 * started (its count 0x7c5a0, which its copy job counts before the first page: 0x1bfc8).
 */
static void show_apply_to_all(const batch_flow *flow)
{
    void *apply = View_FindWidget(flow->view, APPLY_BUTTON);
    if (apply != NULL)
    {
        widget_set_shown(apply, !copy_conflict_is_last(flow->saves, flow->conflict) &&
                                    flow->conflicts != 1);
    }
}

void conflict_page_resume(batch_flow *flow)
{
    show_apply_to_all(flow);
    // The flow's tick places the column by the labels shown now.
    flow->column_placed = 0;
    flow->step = BATCH_STEP_CONFLICT;
    show_contents(flow, 1);
    View_Activate(flow->view);
    View_PageActivateByName(flow->view, OWNS_CONFLICT_PAGE);
    void *ok = View_FindWidget(flow->view, OK_BUTTON);
    if (ok != NULL)
    {
        PhWidget_SetFocus(ok, NULL, FOCUS_MODE);
    }
    // Again once a question's dialog over it is gone, which the input needs after its answer
    // (batch_tick.h).
    flow->refocus_widget = ok;
    flow->refocus_page = OWNS_CONFLICT_PAGE;
}

void conflict_page_push(batch_flow *flow, void *button)
{
    void *apply = View_FindWidget(flow->view, APPLY_BUTTON);
    if (button == apply)
    {
        flow->apply_to_all = !flow->apply_to_all;
        check_box_set(apply, flow->apply_to_all);
    }
    else if (button == View_FindWidget(flow->view, OK_BUTTON))
    {
        batch_menu_conflict_answered(flow, 0, flow->apply_to_all);
    }
    else if (overwrites(flow) && button == View_FindWidget(flow->view, OVERWRITE_BUTTON))
    {
        batch_menu_conflict_answered(flow, 1, flow->apply_to_all);
    }
}

void conflict_page_focus_down(batch_flow *flow)
{
    void *apply = View_FindWidget(flow->view, APPLY_BUTTON);
    if (apply != NULL && widget_is_shown(apply))
    {
        PhWidget_SetFocus(apply, NULL, FOCUS_MOVE_MODE);
    }
}

void conflict_page_focus_up(batch_flow *flow)
{
    void *overwrite = View_FindWidget(flow->view, OVERWRITE_BUTTON);
    if (overwrite != NULL && widget_is_shown(overwrite))
    {
        PhWidget_SetFocus(overwrite, NULL, FOCUS_MOVE_MODE);
    }
}

void conflict_page_focus(void *button, int focused)
{
    PhWidget_FocusGlow(button, focused, GLOW_ANIMATED);
}
