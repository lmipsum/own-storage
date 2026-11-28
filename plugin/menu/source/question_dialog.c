// SPDX-License-Identifier: GPL-3.0-or-later
// vsh::MessageDialog as ps3_savedata_plugin (4.82/4.88) opens it on its empty page_dialog_fg: for
// the delete questions (0x1f5c8) with type 0, 5, buttons 1; for the question before a copy is
// cancelled (0xb6bc) with type 0, 0, buttons 1; for a message (0x1f5f8) with type 2, 7, no
// buttons, after it has hidden X's hint and shown O's; for the question whether to copy the saved
// data (0xb44c, msg_savedata_copy_ask2) with type 0, icon 2, buttons 1; always 0x64 last. The
// dialog answers through its callback, 0 for Yes, and goes by itself; ps3_savedata_plugin only
// forgets it then.
#include "question_dialog.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "button_hints.h"
#include "heap_address.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "paf.h"
#include "vsh_types.h"
#include "vshcommon.h"

#define DIALOG_LAST 0x64
// The most units of a dialog's text; more are left out.
#define TEXT_UNITS 192

/** vsh::MessageDialog's arguments for a kind of dialog. */
typedef struct
{
    int type;
    int icon;
    int buttons;
} dialog_style;

static dialog_style style_of(enum question_kind kind)
{
    switch (kind)
    {
    case QUESTION_CANCEL:
        return (dialog_style){0, 0, 1};
    case QUESTION_COPY:
        return (dialog_style){0, 2, 1};
    case QUESTION_NOTICE:
        return (dialog_style){2, 7, 0};
    case QUESTION_DELETE:
    default:
        return (dialog_style){0, 5, 1};
    }
}

/** Keeps the open dialog for recovery, which can take it away. */
static void keep_dialog(const void *dialog)
{
    if (!heap_address_write(OWNS_DIALOG_OPEN, dialog))
    {
        owns_log("dialog not kept");
    }
}

vsh_wstring question_dialog_text(unsigned short *units)
{
    uint32_t length = 0;
    while (units[length] != 0)
    {
        ++length;
    }
    vsh_wstring string = {0, {{0}}, length, VSH_WSTRING_IN_PLACE};
    if (length <= VSH_WSTRING_IN_PLACE)
    {
        for (uint32_t i = 0; i <= length; ++i)
        {
            string.data.text[i] = units[i];
        }
    }
    else
    {
        // The dialog copies the text, so a long one may point at the caller's units as its heap.
        string.data.heap = units;
        string.capacity = length;
    }
    return string;
}

void *question_dialog_open(int view, const unsigned short *text, enum question_kind kind,
                           question_answer on_answer)
{
    View_PageOpen(view, OWNS_DIALOG_PAGE, 0, 0, OWNS_DIALOG_PAGE_PRIORITY, 0, 0);
    View_PageActivateByName(view, OWNS_DIALOG_PAGE);
    void *parent = View_FindWidget(view, OWNS_DIALOG_PAGE);
    if (parent == NULL || text == NULL)
    {
        return NULL;
    }
    unsigned short units[TEXT_UNITS];
    uint32_t length = 0;
    for (; text[length] != 0 && length + 1 < TEXT_UNITS; ++length)
    {
        units[length] = text[length];
    }
    units[length] = 0;
    const vsh_wstring string = question_dialog_text(units);
    const dialog_style style = style_of(kind);
    if (kind == QUESTION_NOTICE)
    {
        button_hints_show_back_only(BACK_HINT_BACK);
    }
    void *dialog = MessageDialog_Open(parent, &string, style.type, (void *)on_answer, style.icon,
                                      style.buttons, (void *)(uintptr_t)view, DIALOG_LAST);
    owns_log_value("dialog opened", (uint32_t)(uintptr_t)dialog);
    if (dialog != NULL)
    {
        keep_dialog(dialog);
    }
    return dialog;
}

void question_dialog_answered(void)
{
    cellFsUnlink(OWNS_DIALOG_OPEN);
}
