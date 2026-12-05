// SPDX-License-Identifier: GPL-3.0-or-later
// vshcommon's button navigation, as explore_plugin (0x13b18) and ps3_savedata_plugin (0x53f4,
// 0x127bc) use it: each word is set with a call that returns a std::wstring in the buffer its
// first argument names, which the caller destroys; then each hint is shown.
#include "button_hints.h"

#include <stddef.h>

#include "paf.h"
#include "vsh_types.h"
#include "vshcommon.h"

typedef void (*set_words)(vsh_wstring *returned, const unsigned short *text);

/** Sets a hint's word, and frees the string the call returns. */
static void set_hint_words(set_words set, const unsigned short *text)
{
    if (text == NULL)
    {
        return;
    }
    vsh_wstring returned = {0, {{0}}, 0, VSH_WSTRING_IN_PLACE};
    set(&returned, text);
    if (returned.capacity > VSH_WSTRING_IN_PLACE && returned.data.heap != NULL)
    {
        vsh_delete(returned.data.heap);
    }
}

/** O's word: system_plugin's msg_cancel, as the Saved Data Utility asks for it, or "Back". */
static const unsigned short *back_words(enum back_hint back)
{
    const int system = View_Find("system_plugin");
    const unsigned short *cancel =
        back == BACK_HINT_CANCEL && system != 0 ? View_GetString(system, "msg_cancel") : NULL;
    return cancel != NULL ? cancel : GetString_Back();
}

void button_hints_show(enum back_hint back)
{
    set_hint_words(SetButtonNavigationString_Enter, GetString_Enter());
    set_hint_words(SetButtonNavigationString_Back, back_words(back));
    ShowButtonNavigation_Enter(1);
    ShowButtonNavigation_Back(1);
}

void button_hints_show_back_only(enum back_hint back)
{
    set_hint_words(SetButtonNavigationString_Back, back_words(back));
    ShowButtonNavigation_Enter(0);
    ShowButtonNavigation_Back(1);
}

void button_hints_hide(void)
{
    ShowButtonNavigation_Enter(0);
    ShowButtonNavigation_Back(0);
    set_hint_words(SetButtonNavigationString_Back, GetString_Back());
}
