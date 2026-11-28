// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_action.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>

#include "owns_log.h"
#include "owns_paths.h"
#include "owns_text.h"
#include "save_folder_name.h"
#include "vsh_types.h"

/**
 * Whether a text is a save folder's name as the console gives them; another text could end the
 * action's line and add another for the app.
 */
static int name_valid(const char *name)
{
    size_t length = 0;
    while (length <= SAVE_FOLDER_NAME_MAX && name[length] != '\0')
    {
        ++length;
    }
    return save_folder_name_valid(name, length);
}

/** Replaces the action file with a text, as a row's script deletes an older action first. */
static int write_action(const char *text)
{
    cellFsUnlink(OWNS_ACTION_FILE);
    if (!owns_write_file(OWNS_ACTION_FILE, text))
    {
        owns_log("action not written");
        cellFsUnlink(OWNS_ACTION_FILE);
        return 0;
    }
    owns_log(text);
    return 1;
}

size_t app_action_copy_line(const destination *where, char *text, size_t room)
{
    const int usb = where->kind == DESTINATION_USB;
    const char *action = usb ? APP_ACTION_COPY_TO_USB : APP_ACTION_COPY_TO_USER;
    const int digits = usb ? DESTINATION_USB_DIGITS : DESTINATION_USER_DIGITS;
    const size_t length = owns_text_append(text, 0, room, action);
    const size_t whole = owns_text_put_decimal(text, length, room, where->number, digits);
    return length == owns_text_length(action) && whole == length + (size_t)digits ? whole : 0;
}

int app_action_write_batch(const char *first_line, const save_batch *saves)
{
    size_t room = owns_text_length(first_line) + 1;
    for (uint32_t i = 0; i < saves->count; ++i)
    {
        if (saves->saves[i].selected && !name_valid(saves->saves[i].name))
        {
            owns_log("no action: a name not valid");
            return 0;
        }
        room +=
            saves->saves[i].selected ? sizeof APP_ACTION_OVERWRITE_MARK + SAVE_FOLDER_NAME_MAX : 0;
    }
    char *text = (char *)vsh_new((unsigned int)room);
    if (text == NULL)
    {
        return 0;
    }
    size_t length = owns_text_append(text, 0, room, first_line);
    for (uint32_t i = 0; i < saves->count; ++i)
    {
        if (saves->saves[i].selected)
        {
            length = owns_text_append(text, length, room, "\n");
            if (saves->saves[i].overwrite)
            {
                length = owns_text_append(text, length, room, APP_ACTION_OVERWRITE_MARK);
            }
            length = owns_text_append(text, length, room, saves->saves[i].name);
        }
    }
    const int written = write_action(text);
    vsh_delete(text);
    return written;
}
