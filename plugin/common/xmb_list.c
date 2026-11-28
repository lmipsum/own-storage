// SPDX-License-Identifier: GPL-3.0-or-later
// paf's PhXmList, as the 4.82/4.88 vsh.self uses it: its FocusIn sets the byte at +0x3a1 and
// FocusOut clears it; it keeps its item count at +0x290 and its focused item at +0x29c.
#include "xmb_list.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "vtable.h"
#include "widget_tree.h"

#define XMLIST_FOCUS_FLAG 0x3a1
#define XMLIST_ITEM_COUNT 0x290
#define XMLIST_FOCUSED_ITEM 0x29c

int xmb_lists(void **lists, int room)
{
    const int explore = View_Find("explore_plugin");
    void *root = explore != 0 ? View_PageRoot(explore, XMB_LIST_PAGE) : NULL;
    return root != NULL ? widget_tree_find(root, PhXmList_WidgetType(), lists, room) : 0;
}

void *xmb_focused_list(void)
{
    void *lists[XMB_LISTS_MAX];
    const int count = xmb_lists(lists, XMB_LISTS_MAX);
    // The level FocusIn flagged; without a flag, the last one found.
    int chosen = count - 1;
    for (int i = 0; i < count; ++i)
    {
        if (*(const volatile uint8_t *)((uintptr_t)lists[i] + XMLIST_FOCUS_FLAG) != 0)
        {
            chosen = i;
        }
    }
    return chosen >= 0 ? lists[chosen] : NULL;
}

int32_t xmb_list_item_count(const void *list)
{
    return (int32_t)object_word(list, XMLIST_ITEM_COUNT);
}

int32_t xmb_list_focused_index(const void *list)
{
    return (int32_t)object_word(list, XMLIST_FOCUSED_ITEM);
}

void *xmb_list_item(void *list, int32_t index)
{
    return index >= 0 && index < xmb_list_item_count(list)
               ? PhXmList_GetItemWidget(list, (int)index)
               : NULL;
}

void *xmb_list_if_open(uint32_t address)
{
    void *lists[XMB_LISTS_MAX];
    const int count = xmb_lists(lists, XMB_LISTS_MAX);
    for (int i = 0; i < count; ++i)
    {
        if ((uint32_t)(uintptr_t)lists[i] == address)
        {
            return lists[i];
        }
    }
    return NULL;
}
