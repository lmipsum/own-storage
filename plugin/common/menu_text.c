// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu_text.h"

#include <stddef.h>

#include "owns_paths.h"
#include "paf.h"
#include "utf8.h"

// Room for a count's digits, a 32-bit number's at most.
#define COUNT_UNITS 12

/** A plugin's text by its RCO label; NULL when the plugin is not loaded or lacks it. */
static const unsigned short *plugin_text(const char *plugin, const char *label)
{
    const int view = View_Find(plugin);
    return view != 0 ? View_GetString(view, label) : NULL;
}

const unsigned short *menu_text(const menu_label *label)
{
    const unsigned short *text =
        label->borrowed ? plugin_text("explore_plugin", label->label) : NULL;
    return text != NULL ? text : plugin_text(OWNS_MENU_VIEW, label->label);
}

void menu_text_with_value(const menu_label *label, const unsigned short *value,
                          unsigned short *units, size_t room)
{
    const unsigned short *format = menu_text(label);
    size_t length = 0;
    for (size_t i = 0; format != NULL && format[i] != 0; ++i)
    {
        if (format[i] == '%' && format[i + 1] == '1')
        {
            for (size_t v = 0; value != NULL && value[v] != 0; ++v)
            {
                length = utf16_put(units, length, room, value[v]);
            }
            ++i;
        }
        else
        {
            length = utf16_put(units, length, room, format[i]);
        }
    }
    units[length] = 0;
}

void menu_text_with_count(const menu_label *label, const char *count, unsigned short *units,
                          size_t room)
{
    unsigned short digits[COUNT_UNITS];
    size_t length = 0;
    for (size_t d = 0; count[d] != '\0'; ++d)
    {
        length = utf16_put(digits, length, COUNT_UNITS, (unsigned char)count[d]);
    }
    digits[length] = 0;
    menu_text_with_value(label, digits, units, room);
}
