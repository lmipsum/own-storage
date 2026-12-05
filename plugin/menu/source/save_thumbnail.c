// SPDX-License-Identifier: GPL-3.0-or-later
// ps3_savedata_plugin (4.82/4.88) makes its thumbnail a paf::PhXmItem of its own, a child of the
// page's root (0x33bf8): placed by metric 0xcfe, its icon sized (vec4 0, 0, 0, 0x112, 0x118, 0),
// style 0x4e at 6, style 0x69 at 0x131 and 0.0, colour styles 0x56 and 0x58 white and clear, text
// part 5 empty, object flags 0x10008, texture slots 0, 2 and 3 empty, its colour clear. A save's
// icon goes into slot 0, or explore_plugin's ps3sd_tex_default, then the icon is sized again and
// faded in (0x22e94). Its pages set the item's style 0x4e to 7 and 0x69 to 0x924 once it is made
// (0x26208). Its icons are decoded on its view's heap (the view's +0x14c, its +8) into a pool of
// its own: 0x100000 bytes for the one save its delete page shows (0x21008).
// For more than one save, 300 ms after the icon fades in (a timer on thumb_info_base, 0x23090), it
// stacks five planes behind the item (0x25140): each 0x290 bytes from paf_new, a child of
// thumb_info_base, its texture tex_aa_plane, its colour clear, sized by metric 0x50000 to
// (320, 176); each moved by (15 * t, 1.4 * i), t = 0.05 * i + 0.01 * i * i, and turned by -t
// (kinds 0x0100000c and 0x01000006, mode 4, 300 + 20 * i ms), faded in to white at an alpha that
// starts at 0.2 and drops by 0.01, from the fourth on by 0.068 (kind 0x01000002, mode 0, 200 ms),
// and drawn behind the one before (flags 0x10). Here the animations' delay stands in for the timer.
#include "save_thumbnail.h"

#include <stddef.h>
#include <stdint.h>

#include "destination_list.h"
#include "icon_surface.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "paf.h"
#include "paf_surface.h"
#include "vtable.h"
#include "widget_look.h"
#include "widget_text.h"

#define ITEM_BYTES 0x304
#define ITEM_X_METRIC 0xcfe
#define ICON_X_METRIC 0x112
#define ICON_Y_METRIC 0x118
#define ITEM_STYLE 0x4e
#define ITEM_STYLE_VALUE 6
#define ITEM_FLOAT_STYLE 0x69
#define ITEM_FLOAT_STYLE_VALUE 0x131
#define ITEM_COLOUR_STYLE 0x56
#define ITEM_OTHER_COLOUR_STYLE 0x58
#define ITEM_TEXT_PART 5
#define ITEM_OBJECT_FLAGS 0x10008
#define POOL_BYTES 0x100000
#define POOL_NAME "owns_thumbnail"
#define VIEW_MEMORY 0x14c
#define MEMORY_HEAP 8
#define PAGE_ITEM_STYLE_VALUE 7
#define PAGE_ITEM_FLOAT_STYLE_VALUE 0x924
#define ICON_FILE "/ICON0.PNG"
#define PATH_BYTES 128
#define STACK_BASE "thumb_info_base"
#define STACK_PLANE_BYTES 0x290
#define STACK_TEXTURE "tex_aa_plane"
#define STACK_TEXTURE_SLOT 0
#define STACK_SIZE_METRIC 0x50000
#define STACK_WIDTH 320.0f
#define STACK_HEIGHT 176.0f
#define STACK_DELAY_MILLISECONDS 300.0f
#define STACK_MOVE_MILLISECONDS 300.0f
#define STACK_MOVE_STEP_MILLISECONDS 20.0f
#define STACK_FADE_MILLISECONDS 200.0f
#define STACK_FIRST_ALPHA 0.2f
#define STACK_NEAR_ALPHA_STEP 0.01f
#define STACK_FAR_ALPHA_STEP 0.068f
#define STACK_NEAR_PLANES 3
#define STACK_TURN_STEP 0.05f
#define STACK_TURN_GROWTH 0.01f
#define STACK_SHIFT_X 15.0f
#define STACK_SHIFT_Y 1.4f
#define ANIMATE_OFFSET 0x0100000c
#define ANIMATE_TURN 0x01000006
#define ANIMATE_TINT 0x01000002
#define ANIMATE_EASED 4
#define ANIMATE_EVEN 0
#define DRAW_BEHIND 0x10

// The item's texture slots the system empties: its icon, and two more.
static const int kEmptySlots[] = {BATCH_THUMBNAIL_ICON_SLOT, 2, 3};

void *save_thumbnail_view_heap(int view)
{
    const uint32_t memory = object_word((const void *)(uintptr_t)view, VIEW_MEMORY);
    return memory != 0
               ? (void *)(uintptr_t)object_word((const void *)(uintptr_t)memory, MEMORY_HEAP)
               : NULL;
}

void *save_thumbnail_pool(batch_flow *flow)
{
    if (flow->thumbnail_pool.pool == NULL &&
        !surface_pool_create(&flow->thumbnail_pool, POOL_BYTES, POOL_NAME))
    {
        return NULL;
    }
    return flow->thumbnail_pool.pool;
}
/** Sizes the item's icon, as the system does when it makes the item and when it sets the icon. */
static void size_icon(void *item)
{
    const float zero[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
    PhXmItem_IconSize(item, zero, 0.0f, 0.0f, ICON_X_METRIC, ICON_Y_METRIC, 0);
}

/** The item, as the system makes it, still clear; NULL when the page has no root. */
static void *create_item(int view)
{
    void *parent = View_FindWidget(view, OWNS_LIST_PAGE);
    void *item = parent != NULL ? paf_new(ITEM_BYTES) : NULL;
    if (item == NULL)
    {
        return NULL;
    }
    PhXmItem_ctor(item, parent, NULL);
    const float white_clear[4] __attribute__((aligned(16))) = {1.0f, 1.0f, 1.0f, 0.0f};
    const unsigned short empty[1] = {0};
    widget_set_layout_position(item, ITEM_X_METRIC, 0, 0, 0.0f, 0.0f);
    size_icon(item);
    widget_set_style(item, ITEM_STYLE, ITEM_STYLE_VALUE);
    widget_set_style_with_float(item, ITEM_FLOAT_STYLE, ITEM_FLOAT_STYLE_VALUE, 0.0f);
    widget_set_colour_style(item, ITEM_COLOUR_STYLE, white_clear);
    widget_set_colour_style(item, ITEM_OTHER_COLOUR_STYLE, white_clear);
    widget_set_text(item, ITEM_TEXT_PART, empty);
    PhWidget_SetObjectFlags(item, ITEM_OBJECT_FLAGS);
    for (size_t i = 0; i < sizeof kEmptySlots / sizeof kEmptySlots[0]; ++i)
    {
        widget_set_texture(item, NULL, kEmptySlots[i]);
    }
    widget_make_clear(item);
    return item;
}

/** The save's icon at a destination, decoded; NULL when the destination has no icon of it. */
static void *destination_icon(const destination *where, const char *name, void *heap, void *pool)
{
    char path[PATH_BYTES];
    const size_t length = destination_save_folder(where, name, path, sizeof path);
    owns_text_append(path, length, sizeof path, ICON_FILE);
    return length > 0 && owns_file_exists(path) ? icon_surface_load(path, heap, pool) : NULL;
}

/**
 * The save's icon on this PS3, a copy's chosen destination first; NULL for a save only in the
 * cloud.
 */
static void *save_icon(batch_flow *flow, const batch_save *save)
{
    void *heap = save_thumbnail_view_heap(flow->view);
    if (heap == NULL || save_thumbnail_pool(flow) == NULL)
    {
        return NULL;
    }
    void *icon = flow->kind != BATCH_DELETE_SELECTED
                     ? destination_icon(&flow->chosen, save->name, heap, flow->thumbnail_pool.pool)
                     : NULL;
    destination user;
    if (icon == NULL && destination_current_user(&user))
    {
        icon = destination_icon(&user, save->name, heap, flow->thumbnail_pool.pool);
    }
    owns_log_value("save icon", (uint32_t)(uintptr_t)icon);
    return icon;
}

/** Deletes the planes stacked behind the thumbnail, if any. */
static void remove_stack(batch_flow *flow)
{
    for (int i = 0; i < BATCH_THUMBNAIL_STACK; ++i)
    {
        if (flow->thumbnail_stack[i] != NULL)
        {
            widget_delete(flow->thumbnail_stack[i]);
            flow->thumbnail_stack[i] = NULL;
        }
    }
}

/** A plane of the stack, the index-th behind the thumbnail, as the system places and fades it. */
static void *create_stack_plane(void *base, int index, float alpha)
{
    void *plane = paf_new(STACK_PLANE_BYTES);
    if (plane == NULL)
    {
        return NULL;
    }
    PhPlane_ctor(plane, base, NULL);
    widget_set_plugin_texture(plane, "explore_plugin", STACK_TEXTURE, STACK_TEXTURE_SLOT);
    const float clear_white[4] __attribute__((aligned(16))) = {1.0f, 1.0f, 1.0f, 0.0f};
    widget_set_colour(plane, clear_white);
    widget_set_layout_size(plane, STACK_SIZE_METRIC, STACK_SIZE_METRIC, 0, STACK_WIDTH,
                           STACK_HEIGHT);
    const float step = (float)index;
    const float turn = step * STACK_TURN_STEP + (float)(index * index) * STACK_TURN_GROWTH;
    const float milliseconds = STACK_MOVE_MILLISECONDS + step * STACK_MOVE_STEP_MILLISECONDS;
    const float offset[4]
        __attribute__((aligned(16))) = {turn * STACK_SHIFT_X, step * STACK_SHIFT_Y, 0.0f, 0.0f};
    widget_animate_offset(plane, ANIMATE_OFFSET, ANIMATE_EASED, offset, milliseconds,
                          STACK_DELAY_MILLISECONDS);
    const float rotation[4] __attribute__((aligned(16))) = {0.0f, 0.0f, -turn, 1.0f};
    widget_animate(plane, ANIMATE_TURN, ANIMATE_EASED, rotation, milliseconds,
                   STACK_DELAY_MILLISECONDS);
    const float tint[4] __attribute__((aligned(16))) = {1.0f, 1.0f, 1.0f, alpha};
    widget_animate(plane, ANIMATE_TINT, ANIMATE_EVEN, tint, STACK_FADE_MILLISECONDS,
                   STACK_DELAY_MILLISECONDS);
    return plane;
}

void save_thumbnail_show_stack(batch_flow *flow)
{
    void *base = View_FindWidget(flow->view, STACK_BASE);
    if (base == NULL || flow->thumbnail == NULL)
    {
        return;
    }
    remove_stack(flow);
    const void *front = flow->thumbnail;
    float alpha = STACK_FIRST_ALPHA;
    for (int i = 0; i < BATCH_THUMBNAIL_STACK; ++i)
    {
        alpha -= i < STACK_NEAR_PLANES ? STACK_NEAR_ALPHA_STEP : STACK_FAR_ALPHA_STEP;
        void *plane = create_stack_plane(base, i, alpha);
        if (plane == NULL)
        {
            return;
        }
        PhWidget_ReorderChildren(base, plane, front, DRAW_BEHIND);
        flow->thumbnail_stack[i] = plane;
        front = plane;
    }
}

void save_thumbnail_show(batch_flow *flow, const batch_save *save)
{
    // One save's thumbnail has no stack, as when a copy's conflict page follows its question.
    remove_stack(flow);
    if (save == NULL)
    {
        if (flow->thumbnail != NULL)
        {
            widget_set_shown(flow->thumbnail, 0);
        }
        return;
    }
    if (flow->thumbnail == NULL)
    {
        flow->thumbnail = create_item(flow->view);
        if (flow->thumbnail == NULL)
        {
            owns_log("thumbnail not made");
            return;
        }
        widget_set_style(flow->thumbnail, ITEM_STYLE, PAGE_ITEM_STYLE_VALUE);
        widget_set_style_with_float(flow->thumbnail, ITEM_FLOAT_STYLE, PAGE_ITEM_FLOAT_STYLE_VALUE,
                                    0.0f);
    }
    void *icon = save_icon(flow, save);
    if (icon != NULL)
    {
        widget_set_texture(flow->thumbnail, icon, BATCH_THUMBNAIL_ICON_SLOT);
        surface_release(icon);
    }
    else
    {
        widget_set_plugin_texture(flow->thumbnail, "explore_plugin", "ps3sd_tex_default",
                                  BATCH_THUMBNAIL_ICON_SLOT);
    }
    size_icon(flow->thumbnail);
    widget_fade_in(flow->thumbnail);
}
