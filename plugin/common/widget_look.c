// SPDX-License-Identifier: GPL-3.0-or-later
// paf::PhWidget (4.82/4.88 vsh.self), as ps3_savedata_plugin uses it: the shown flags at +0xf9 and
// +0xfa, followed by UpdateCameras (its 0x11fb4 and 0x11fec); the layout position and size at
// vtable +0x58 and +0x5c, three metric words and a vec4 by value; SetTexture at +0x110, from a
// surface reference, which the widget counts for itself; a style at +0xa8, a colour style at +0xb0
// (a vec4 by reference), a part's colour style at +0xc0 (the part, the style, a vec4 by reference,
// as its OK button's grey 0x22d14 sets it), a style of a value and a float at +0xec and a part's
// style flag at +0xb8; the widget's own SetFocus at +0x130 (no event, mode 2), which, unlike paf's
// exported PhWidget::SetFocus, also starts a button's focus image (its 0x204c8); the flags word at
// +0x24, whose bits its OK (0x22dc4) and its boxes (0x136f0) set and clear; a label's measure at
// +0xe4 (kind 1, part 0x16, as its button panel's layout 0x2374c calls it);
// the animation at +0x13c, which its fades call with 0x01000003, 5, the target colour, 0, the
// duration and no delay, and which its thumbnail starts with mode 0, a clear colour and no
// duration (0x33f74); the animation by an offset at +0x140 and the colour setter at +0x80, as its
// thumbnail's stack of planes calls them (0x25140); the deleting destructor at +0x10, which takes
// those planes away (0x234a0).
#include "widget_look.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "paf_surface.h"
#include "vtable.h"

#define WIDGET_SHOWN 0xf9
#define WIDGET_SHOWN_TOO 0xfa
#define SET_LAYOUT_POSITION_SLOT 0x58
#define SET_LAYOUT_SIZE_SLOT 0x5c
#define MEASURE_SLOT 0xe4
#define MEASURE_KIND 1
#define MEASURE_LABEL_PART 0x16
// A label not laid out yet measures about nothing (the system waits for more than 0.1).
#define LABEL_WIDTH_LAID_OUT 0.1f
#define SET_STYLE_SLOT 0xa8
#define SET_PART_STYLE_SLOT 0xb8
#define SET_COLOUR_STYLE_SLOT 0xb0
#define SET_PART_COLOUR_STYLE_SLOT 0xc0
#define WIDGET_FLAGS 0x24
#define SET_FOCUS_SLOT 0x130
#define FOCUS_MODE 2
#define SET_STYLE_WITH_FLOAT_SLOT 0xec
#define SET_TEXTURE_SLOT 0x110
#define ANIMATE_SLOT 0x13c
#define ANIMATE_OFFSET_SLOT 0x140
#define SET_COLOUR_SLOT 0x80
#define DELETE_SLOT 0x10
#define ANIMATE_COLOUR 0x01000003
#define ANIMATE_MODE 5
#define ANIMATE_AT_ONCE 0
#define FADE_MILLISECONDS 200.0f

/**
 * A vec4 as paf takes it by value, two doublewords, or by reference: paf loads it with vector
 * instructions, which take a 16-byte aligned address.
 */
typedef union __attribute__((aligned(16)))
{
    float value[4];
    uint64_t words[2];
} vec4_words;

void widget_set_shown(void *widget, int shown)
{
    *(volatile uint8_t *)((uintptr_t)widget + WIDGET_SHOWN) = shown != 0;
    *(volatile uint8_t *)((uintptr_t)widget + WIDGET_SHOWN_TOO) = shown != 0;
    PhWidget_UpdateCameras(widget);
}

int widget_is_shown(const void *widget)
{
    return *(const volatile uint8_t *)((uintptr_t)widget + WIDGET_SHOWN) != 0;
}

void widget_animate(void *widget, int kind, int mode, const float *target, float milliseconds,
                    float delay)
{
    typedef int (*animate)(void *widget, int kind, int mode, const float *target, int unused,
                           float milliseconds, float delay);
    ((animate)virtual_function(widget, ANIMATE_SLOT))(widget, kind, mode, target, 0, milliseconds,
                                                      delay);
}

void widget_animate_offset(void *widget, int kind, int mode, const float *offset,
                           float milliseconds, float delay)
{
    typedef int (*animate)(void *widget, int kind, int mode, int unused, int unused_too,
                           int unused_three, const float *offset, int unused_four,
                           float milliseconds, float delay);
    ((animate)virtual_function(widget, ANIMATE_OFFSET_SLOT))(widget, kind, mode, 0, 0, 0, offset, 0,
                                                             milliseconds, delay);
}

void widget_set_colour(void *widget, const float *colour)
{
    typedef int (*set_colour)(void *widget, const float *colour);
    ((set_colour)virtual_function(widget, SET_COLOUR_SLOT))(widget, colour);
}

void widget_delete(void *widget)
{
    typedef void (*delete_widget)(void *widget);
    ((delete_widget)virtual_function(widget, DELETE_SLOT))(widget);
}

void widget_fade_to(void *widget, float alpha)
{
    widget_fade_over(widget, alpha, FADE_MILLISECONDS);
}

void widget_fade_over(void *widget, float alpha, float milliseconds)
{
    const float target[4] __attribute__((aligned(16))) = {alpha, alpha, alpha, alpha};
    widget_animate(widget, ANIMATE_COLOUR, ANIMATE_MODE, target, milliseconds, 0.0f);
}

void widget_fade_in(void *widget)
{
    widget_set_shown(widget, 1);
    widget_fade_to(widget, 1.0f);
}

void widget_make_clear(void *widget)
{
    const float clear[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
    widget_animate(widget, ANIMATE_COLOUR, ANIMATE_AT_ONCE, clear, 0.0f, 0.0f);
}

/** Calls one of the two layout setters, which take the same arguments. */
static void set_layout(void *widget, uint32_t slot, int x, int y, int z, float offset_x,
                       float offset_y)
{
    const vec4_words offset = {{offset_x, offset_y, 0.0f, 0.0f}};
    typedef int (*set)(void *widget, int x, int y, int z, uint64_t vec_xy, uint64_t vec_zw);
    ((set)virtual_function(widget, slot))(widget, x, y, z, offset.words[0], offset.words[1]);
}

void widget_set_layout_position(void *widget, int x, int y, int z, float offset_x, float offset_y)
{
    set_layout(widget, SET_LAYOUT_POSITION_SLOT, x, y, z, offset_x, offset_y);
}

float widget_label_width(void *button)
{
    vec4_words size = {{0.0f, 0.0f, 0.0f, 0.0f}};
    typedef int (*measure)(void *widget, int kind, int part, float *size);
    ((measure)virtual_function(button, MEASURE_SLOT))(button, MEASURE_KIND, MEASURE_LABEL_PART,
                                                      size.value);
    return size.value[0];
}

float widget_widest_label(void *const *buttons, size_t count)
{
    float widest = 0.0f;
    for (size_t i = 0; i < count; ++i)
    {
        if (!widget_is_shown(buttons[i]))
        {
            continue;
        }
        const float width = widget_label_width(buttons[i]);
        if (width <= LABEL_WIDTH_LAID_OUT)
        {
            return 0.0f;
        }
        widest = width > widest ? width : widest;
    }
    return widest;
}

void widget_set_layout_size(void *widget, int x, int y, int z, float offset_x, float offset_y)
{
    set_layout(widget, SET_LAYOUT_SIZE_SLOT, x, y, z, offset_x, offset_y);
}

void widget_set_texture(void *widget, void *surface, int slot)
{
    void *reference = surface;
    typedef int (*set_texture)(void *widget, void *const *reference, int slot);
    ((set_texture)virtual_function(widget, SET_TEXTURE_SLOT))(widget, &reference, slot);
}

int widget_set_plugin_texture(void *widget, const char *plugin, const char *texture, int slot)
{
    const int view = View_Find(plugin);
    // A surface reference, its first word the surface, which counts one reference for us.
    uint32_t reference[4] = {0, 0, 0, 0};
    if (view != 0)
    {
        View_GetTexture(reference, view, texture);
    }
    void *surface = (void *)(uintptr_t)reference[0];
    if (surface == NULL)
    {
        return 0;
    }
    widget_set_texture(widget, surface, slot);
    surface_release(surface);
    return 1;
}

void widget_set_style(void *widget, int style, int value)
{
    typedef int (*set_style)(void *widget, int style, int value);
    ((set_style)virtual_function(widget, SET_STYLE_SLOT))(widget, style, value);
}

void widget_set_part_style(void *widget, int part, int style, int value)
{
    typedef int (*set_style)(void *widget, int part, int style, int value);
    ((set_style)virtual_function(widget, SET_PART_STYLE_SLOT))(widget, part, style, value);
}

void widget_set_colour_style(void *widget, int style, const float *colour)
{
    typedef int (*set_style)(void *widget, int style, const float *colour);
    ((set_style)virtual_function(widget, SET_COLOUR_STYLE_SLOT))(widget, style, colour);
}

void widget_set_part_colour_style(void *widget, int part, int style, const float *colour)
{
    typedef int (*set_style)(void *widget, int part, int style, const float *colour);
    ((set_style)virtual_function(widget, SET_PART_COLOUR_STYLE_SLOT))(widget, part, style, colour);
}

void widget_set_focus(void *widget)
{
    typedef void (*set_focus)(void *widget, void *event, unsigned int mode);
    ((set_focus)virtual_function(widget, SET_FOCUS_SLOT))(widget, NULL, FOCUS_MODE);
}

void widget_set_flags(void *widget, uint32_t flags, int set)
{
    volatile uint32_t *word = (volatile uint32_t *)((uintptr_t)widget + WIDGET_FLAGS);
    *word = set ? (*word | flags) : (*word & ~flags);
}

void widget_set_style_with_float(void *widget, int style, int value, float number)
{
    typedef int (*set_style)(void *widget, int style, int value, float number);
    ((set_style)virtual_function(widget, SET_STYLE_WITH_FLOAT_SLOT))(widget, style, value, number);
}
