// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.82/4.88) hands xmb_plugin its categories through the view interface 'CAT0'
// (its 0x1b5e0), whose +0x20 is FocusIn(category, focused item, event) (its 0x1ba6c): it focuses
// the category's entry, taking the focus from any other, and the category's open lists. xmb_plugin
// calls it with its PhXmBar's focused category, kept at +0x2a8 (its 0x3e8), the bar's
// GetFocusedItemIndex(-1) (its 0x497c) and no event (its 0x7e18, 0x8adc). The list dialog's open
// focuses an entry of the dialog's own (explore_plugin 0x33a54), which its close leaves focused
// (0x338cc).
#include "xmb_category.h"

#include <stddef.h>
#include <stdint.h>

#include "explore_command.h"
#include "owns_log.h"
#include "paf.h"
#include "vtable.h"
#include "widget_tree.h"

#define CATEGORY_INTERFACE 0x43415430 // 'CAT0'
#define CATEGORY_FOCUS_IN_SLOT 8
#define BAR_PAGE "page_xmb"
#define BAR_FOCUSED_CATEGORY 0x2a8
#define CURRENT_CATEGORY (-1)

/** The XMB's bar of categories; NULL when xmb_plugin shows none. */
static void *xmb_bar(void)
{
    const int xmb = View_Find("xmb_plugin");
    void *root = xmb != 0 ? View_PageRoot(xmb, BAR_PAGE) : NULL;
    void *bar = NULL;
    return root != NULL && widget_tree_find(root, PhXmBar_WidgetType(), &bar, 1) == 1 ? bar : NULL;
}

void xmb_category_refocus(void)
{
    void *bar = xmb_bar();
    const void *const *categories = explore_interface(CATEGORY_INTERFACE);
    if (bar == NULL || categories == NULL || categories[CATEGORY_FOCUS_IN_SLOT] == NULL)
    {
        owns_log("category not refocused");
        return;
    }
    const int category = (int)object_word(bar, BAR_FOCUSED_CATEGORY);
    const int item = PhXmBar_GetFocusedItemIndex(bar, CURRENT_CATEGORY);
    typedef void (*focus_in)(int category, int item, void *event);
    ((focus_in)categories[CATEGORY_FOCUS_IN_SLOT])(category, item, NULL);
    owns_log_value("category refocused", (uint32_t)category);
}
