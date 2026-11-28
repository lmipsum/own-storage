// SPDX-License-Identifier: GPL-3.0-or-later
// paf's widgets, as the 4.82/4.88 vsh.self uses them: a PhWidget's vtable +0 is IsInherit (a class
// name pointer, as WidgetType returns it); +0xec is its children's count.
#include "widget_tree.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "vtable.h"

// The walk stops this deep and after this many widgets, so a tree it does not expect cannot keep
// it going.
#define WALK_MAX_DEPTH 8
#define WALK_MAX_WIDGETS 600
#define WIDGET_CHILD_COUNT 0xec
#define WIDGET_IS_INHERIT_SLOT 0x0

int widget_is(void *widget, const char *type)
{
    typedef int (*is_inherit)(void *widget, const char *type);
    return ((is_inherit)virtual_function(widget, WIDGET_IS_INHERIT_SLOT))(widget, type) != 0;
}

int widget_child_count(const void *widget)
{
    return (int)object_word(widget, WIDGET_CHILD_COUNT);
}

int widget_tree_find(void *root, const char *type, void **found, int room)
{
    if (widget_is(root, type))
    {
        found[0] = root;
        return 1;
    }
    void *path[WALK_MAX_DEPTH];
    int next[WALK_MAX_DEPTH];
    int depth = 0;
    int seen = 0;
    int count = 0;
    path[0] = root;
    next[0] = 0;
    while (depth >= 0 && seen < WALK_MAX_WIDGETS && count < room)
    {
        void *widget = path[depth];
        const int children = widget_child_count(widget);
        if (next[depth] >= children || depth + 1 >= WALK_MAX_DEPTH)
        {
            --depth;
            continue;
        }
        void *child = PhWidget_GetChild(widget, next[depth]++);
        ++seen;
        if (child == NULL)
        {
            continue;
        }
        if (widget_is(child, type))
        {
            found[count++] = child;
            continue;
        }
        ++depth;
        path[depth] = child;
        next[depth] = 0;
    }
    return count;
}
