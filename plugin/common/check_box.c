// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) adds a paf::PhCheckBox to a row's widget for Copy Multiple and
// Delete Multiple (its 0x136f0): 0x378 bytes from paf's new, constructed on the row, created, with
// system_plugin's check mark in texture slot 2, flags 0x491 cleared at +0x24, sized by the layout
// metrics 0x1c4 and 0x1c5 and placed by 0x1c3. A row of a save that cannot be copied gets a
// paf::PhButton there instead: 0x294 bytes from paf's new, constructed on the row with an
// appearance (paf_appear_ctor), with the texture tex_cannot_check in slot 0, flagged, sized and
// placed alike; ps3_savedata_plugin takes the texture from its own resources, explore_plugin's
// have one of that name too. Its "Apply to All" box (0x13df4) is placed by (0, 0x80000, 0) with
// the offset (0, -0.2) instead, and has style 0x12 set to 2 on parts 1 and 2.
#include "check_box.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "vsh_types.h"
#include "widget_look.h"
#include "widget_tree.h"

#define CHECK_BOX_BYTES 0x378
#define CANNOT_CHECK_BYTES 0x294
#define APPEAR_BYTES 0x114
#define CANNOT_CHECK_PLUGIN "explore_plugin"
#define CANNOT_CHECK_TEXTURE "tex_cannot_check"
#define CANNOT_CHECK_TEXTURE_SLOT 0
// The box's check state, a byte.
#define CHECK_BOX_STATE 0x293
// A row's widget has a few children; more are not looked at.
#define CHILDREN_MAX 64
#define FLAGS_CLEARED 0x491u
#define CHECK_TEXTURE_SLOT 2
#define BOX_SIZE_X_METRIC 0x1c4
#define BOX_SIZE_Y_METRIC 0x1c5
#define BOX_POSITION_X_METRIC 0x1c3
#define BUTTON_BOX_POSITION_Y 0x80000
#define BUTTON_BOX_OFFSET_Y (-0.2f)
#define BUTTON_BOX_STYLE 0x12
#define BUTTON_BOX_STYLE_VALUE 2
#define WIDGET_SHOWN 0xf9

/** The child of a class among a widget's children; NULL when it has none. */
static void *find_child(void *item, const char *type)
{
    const int children = widget_child_count(item);
    for (int i = 0; i < children && i < CHILDREN_MAX; ++i)
    {
        void *child = PhWidget_GetChild(item, i);
        if (child != NULL && widget_is(child, type))
        {
            return child;
        }
    }
    return NULL;
}

/** The check box among a widget's children; NULL when it has none. */
static void *find_box(void *item)
{
    return find_child(item, PhCheckBox_WidgetType());
}

/** Flags, sizes and places a row's box, as ps3_savedata_plugin does either kind. */
static void lay_out_box(void *box)
{
    widget_set_flags(box, FLAGS_CLEARED, 0);
    widget_set_layout_size(box, BOX_SIZE_X_METRIC, BOX_SIZE_Y_METRIC, 0, 0.0f, 0.0f);
    widget_set_layout_position(box, BOX_POSITION_X_METRIC, 0, 0, 0.0f, 0.0f);
}

/** Creates a box on a widget, as ps3_savedata_plugin does; NULL without room on paf's heap. */
static void *add_box(void *item, int checked)
{
    void *box = paf_new(CHECK_BOX_BYTES);
    if (box == NULL)
    {
        return NULL;
    }
    PhCheckBox_ctor(box, item, NULL);
    PhCheckBox_Create(box);
    widget_set_plugin_texture(box, "system_plugin", "tex_default_check", CHECK_TEXTURE_SLOT);
    lay_out_box(box);
    PhCheckBox_SetCheck(box, checked, 0);
    return box;
}

void check_box_add_cannot_check(void *item)
{
    if (find_child(item, PhButton_WidgetType()) != NULL)
    {
        return;
    }
    void *appear = vsh_new(APPEAR_BYTES);
    void *button = appear != NULL ? paf_new(CANNOT_CHECK_BYTES) : NULL;
    if (button == NULL)
    {
        if (appear != NULL)
        {
            vsh_delete(appear);
        }
        return;
    }
    paf_appear_ctor(appear, 0, 0, 0);
    PhButton_ctor(button, item, appear);
    widget_set_plugin_texture(button, CANNOT_CHECK_PLUGIN, CANNOT_CHECK_TEXTURE,
                              CANNOT_CHECK_TEXTURE_SLOT);
    lay_out_box(button);
}

void check_box_ensure(void *item, int checked)
{
    void *box = find_box(item);
    if (box == NULL)
    {
        add_box(item, checked);
        return;
    }
    if (*(const volatile uint8_t *)((uintptr_t)box + CHECK_BOX_STATE) != (checked != 0))
    {
        PhCheckBox_SetCheck(box, checked, 0);
    }
    if (*(const volatile uint8_t *)((uintptr_t)box + WIDGET_SHOWN) == 0)
    {
        widget_set_shown(box, 1);
    }
}

void check_box_set(void *item, int checked)
{
    void *box = find_box(item);
    if (box == NULL)
    {
        add_box(item, checked);
        return;
    }
    PhCheckBox_SetCheck(box, checked, 1);
}

void check_box_add_to_button(void *button)
{
    void *box = find_box(button);
    if (box == NULL)
    {
        box = add_box(button, 0);
    }
    if (box == NULL)
    {
        return;
    }
    widget_set_layout_position(box, 0, BUTTON_BOX_POSITION_Y, 0, 0.0f, BUTTON_BOX_OFFSET_Y);
    widget_set_part_style(box, 1, BUTTON_BOX_STYLE, BUTTON_BOX_STYLE_VALUE);
    widget_set_part_style(box, 2, BUTTON_BOX_STYLE, BUTTON_BOX_STYLE_VALUE);
}

void check_box_remove(void *item)
{
    void *box = find_box(item);
    if (box == NULL)
    {
        box = find_child(item, PhButton_WidgetType());
    }
    if (box != NULL)
    {
        widget_delete(box);
    }
}
