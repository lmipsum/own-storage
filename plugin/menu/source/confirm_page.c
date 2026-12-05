// SPDX-License-Identifier: GPL-3.0-or-later
// The Saved Data Utility's delete question (ps3_savedata_plugin, 4.82/4.88): the save's texts on
// its page_plugin_delete, each set with SetText's part 0 (0x3059c), its looks (0x400, 0xc00)
// behind it (0x1e7c8), and over it a vsh::MessageDialog with its question and Yes and No, opened
// on an empty page of its own. The dialog answers through its callback, 0 for Yes, and goes by
// itself; ps3_savedata_plugin only forgets it then. Before its texts are set, the title gets its
// style 0x13 of 0x20 (0x1e694), which places its line as the system's.
#include "confirm_page.h"

#include <stddef.h>
#include <stdint.h>

#include "app_action.h"
#include "button_hints.h"
#include "menu_finish.h"
#include "menu_target.h"
#include "owns_log.h"
#include "owns_paths.h"
#include "paf.h"
#include "question_dialog.h"
#include "widget_look.h"
#include "widget_text.h"
#include "xmb_backdrop.h"

// A text widget's own text.
#define TEXT_PART 0
// ps3_savedata_plugin's style of the delete page's title.
#define TITLE_STYLE 0x13
#define TITLE_STYLE_VALUE 0x20

// The page's text widgets, as owns_menu.json names them after ps3_savedata_plugin's.
static const char *const kTextWidgets[CONFIRM_TEXTS] = {
    [CONFIRM_TITLE] = "text_delete_title",
    [CONFIRM_DATE] = "text_delete_create_date",
    [CONFIRM_SIZE] = "text_delete_data_size",
};

/**
 * Opens the delete page with its texts, the Saved Data Utility's looks behind it. A page that is
 * not built leaves the question without the texts behind it, but still asked.
 */
static void open_page(int view, const confirm_value *values)
{
    xmb_backdrop_set(XMB_BACKDROP_UTILITY);
    View_Activate(view);
    // Only an RCO's first page is built as the view loads; this one must be opened first. What
    // PageOpen returns does not tell: it is 0 for the information page too, which opens; whether
    // the page was built shows by its root.
    View_PageOpen(view, OWNS_DELETE_PAGE, 0, 0, -1, 0, 0);
    if (View_PageRoot(view, OWNS_DELETE_PAGE) == NULL)
    {
        owns_log("delete page not built");
    }
    View_PageActivateByName(view, OWNS_DELETE_PAGE);
    for (int i = 0; i < CONFIRM_TEXTS; ++i)
    {
        void *widget = View_FindWidget(view, kTextWidgets[i]);
        if (widget == NULL)
        {
            owns_log(kTextWidgets[i]);
            continue;
        }
        if (i == CONFIRM_TITLE)
        {
            widget_set_style(widget, TITLE_STYLE, TITLE_STYLE_VALUE);
        }
        if (values[i].units != NULL)
        {
            widget_set_text(widget, TEXT_PART, values[i].units);
        }
        else if (values[i].text != NULL)
        {
            widget_set_utf8(widget, TEXT_PART, values[i].text);
        }
    }
}

void confirm_page_open(int view, const confirm_value *values, const unsigned short *question,
                       question_answer on_answer)
{
    open_page(view, values);
    // As the system's delete question: X's and O's hints under it.
    button_hints_show(BACK_HINT_BACK);
    if (question_dialog_open(view, question, QUESTION_DELETE, on_answer) == NULL)
    {
        menu_close_pages(view, MENU_PAGES_QUESTION, MENU_END_CLOSE);
    }
}

void confirm_page_finish(int view, int result, confirm_batch batch_of, int field)
{
    question_dialog_answered();
    owns_log_value("answer", (uint32_t)result);
    enum menu_end end = MENU_END_CLOSE;
    menu_target target;
    if (result == QUESTION_YES && menu_target_read(&target))
    {
        save_batch *saves = batch_of(menu_target_field(&target, field));
        if (saves != NULL && app_action_write_batch(APP_ACTION_DELETE_SAVES, saves))
        {
            end = MENU_END_START_APP;
        }
        if (saves != NULL)
        {
            save_batch_free(saves);
        }
        menu_target_free(&target);
    }
    menu_close_pages(view, MENU_PAGES_QUESTION, end);
}
