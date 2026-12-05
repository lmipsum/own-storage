// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.82/4.88) hands out the dialog through its interface 1: entry 2 returns the
// dialog's function table, whose +4 opens (name, request), +8 closes (name), +0x14 gives the
// dialog's PhXmList (name, 0), +0x34 and +0x38 fade the dialog in and out (name, milliseconds),
// and +0x3c sets the dialog's alpha at once (name, alpha: its 0x337b4, the widget's alpha with its
// fade stopped). The request is the one ps3_savedata_plugin builds
// for its list dialogs (its 0x5132c): the addresses and their count, the callbacks, a user word
// handed back to every callback, the dialog's style, then 0x180000, 3, 0 and -1. Every dialog
// shows on explore_plugin's page expage_filelist, which its open activates (0x33ec8) and its close
// inactivates (0x3392c); unless the dialog has row focus callbacks, the focused row's sub-title
// scrolls in a text on expage_explore_bg, which the dialog's fade leaves (measured).
#include "list_dialog.h"

#include <stddef.h>

#include "explore_command.h"
#include "owns_log.h"
#include "paf.h"
#include "widget_look.h"

#define EXPLORE_VIEW "explore_plugin"
#define EXPLORE_DIALOG_ENTRY 2
#define DIALOG_PAGE "expage_filelist"
enum dialog_function
{
    DIALOG_OPEN = 1,
    DIALOG_CLOSE = 2,
    DIALOG_LIST = 5,
    DIALOG_FADE_IN = 13,
    DIALOG_FADE_OUT = 14,
    DIALOG_ALPHA = 15,
};
// ps3_savedata_plugin's values for the request's last words, whose meaning is not known.
#define REQUEST_WORD5 0x180000
#define REQUEST_WORD6 3
#define REQUEST_WORD7 0
#define REQUEST_WORD8 (-1)

/** The request explore_plugin's open takes. */
typedef struct
{
    const char *const *uris;
    uint32_t uri_count;
    const uint32_t *callbacks;
    void *user;
    uint32_t style;
    uint32_t word5;
    uint32_t word6;
    uint32_t word7;
    int32_t word8;
} dialog_request;

/** The dialog's function table; NULL when explore_plugin is not loaded or has none. */
static const void *const *dialog_table(void)
{
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    if (entries == NULL || entries[EXPLORE_DIALOG_ENTRY] == NULL)
    {
        return NULL;
    }
    typedef const void *const *(*get_table)(void);
    const void *const *table = ((get_table)entries[EXPLORE_DIALOG_ENTRY])();
    if (table == NULL || table[DIALOG_OPEN] == NULL || table[DIALOG_CLOSE] == NULL ||
        table[DIALOG_LIST] == NULL)
    {
        return NULL;
    }
    return table;
}

void list_dialog_set_callback(list_dialog_source *source, enum list_dialog_callback place,
                              const void *callback)
{
    // explore_plugin calls through the function's descriptor, which a function pointer is here.
    source->callbacks[place] = (uint32_t)(uintptr_t)callback;
}

int list_dialog_open(const char *name, enum list_dialog_style style,
                     const list_dialog_source *source, void *user)
{
    const void *const *table = dialog_table();
    if (table == NULL)
    {
        owns_log("no list dialog in explore_plugin");
        return 0;
    }
    const dialog_request request = {
        source->uris,      1,
        source->callbacks, user,
        (uint32_t)style,   REQUEST_WORD5,
        REQUEST_WORD6,     REQUEST_WORD7,
        REQUEST_WORD8,
    };
    typedef int (*open_dialog)(const char *name, const dialog_request *request);
    // What the open returns is not known to tell; the dialog's list does.
    owns_log_value("list dialog opened",
                   (uint32_t)((open_dialog)table[DIALOG_OPEN])(name, &request));
    return list_dialog_list(name) != NULL;
}

void list_dialog_close(const char *name)
{
    const void *const *table = dialog_table();
    if (table != NULL)
    {
        typedef int (*close_dialog)(const char *name);
        owns_log_value("list dialog closed", (uint32_t)((close_dialog)table[DIALOG_CLOSE])(name));
    }
}

void *list_dialog_list(const char *name)
{
    const void *const *table = dialog_table();
    if (table == NULL)
    {
        return NULL;
    }
    typedef void *(*dialog_list)(const char *name, int zero);
    return ((dialog_list)table[DIALOG_LIST])(name, 0);
}

void list_dialog_set_alpha(const char *name, float alpha)
{
    const void *const *table = dialog_table();
    if (table != NULL && table[DIALOG_ALPHA] != NULL)
    {
        typedef void (*set_alpha)(const char *name, float alpha);
        ((set_alpha)table[DIALOG_ALPHA])(name, alpha);
    }
}

void list_dialog_fade(const char *name, int shown, float milliseconds)
{
    const void *const *table = dialog_table();
    const enum dialog_function fade = shown ? DIALOG_FADE_IN : DIALOG_FADE_OUT;
    if (table != NULL && table[fade] != NULL)
    {
        typedef void (*fade_dialog)(const char *name, float milliseconds);
        ((fade_dialog)table[fade])(name, milliseconds);
    }
}

void list_dialog_refocus(void)
{
    const int explore = View_Find(EXPLORE_VIEW);
    if (explore != 0)
    {
        View_PageActivateByName(explore, DIALOG_PAGE);
    }
}
