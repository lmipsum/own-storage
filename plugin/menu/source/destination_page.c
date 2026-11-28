// SPDX-License-Identifier: GPL-3.0-or-later
// The chooser's rows come from a list file the page writes. explore_plugin keeps every list file it
// parsed by its path until the XMB reloads, so the file is named after its content: other rows, as
// when a USB device was plugged in, are another file.
#include "destination_page.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stddef.h>
#include <stdint.h>

#include "batch_menu.h"
#include "destination_list.h"
#include "list_page.h"
#include "menu_text.h"
#include "owns_log.h"
#include "owns_text.h"
#include "vsh_types.h"
#include "xmb_list.h"

#define FILE_START "/dev_hdd0/tmp/owns_dest_"
#define FILE_END ".xml"
#define VIEW_ID "owns_destinations"
#define URI_START "xmb://localhost"
// The rows' keys: the letter, then the row's index.
#define ROW_KEY "d"
// A user's row shows the system's avatar; a USB device's row the icon explore_plugin's media table
// (4.82/4.88, 0x286c60) gives a USB mass storage, as on the Saved Data Utility's USB rows.
#define USER_ICON "tex_Avatar_Default"
#define USB_ICON "item_tex_usb_connection"
// Room for the document's own lines and for each row, its name escaped.
#define DOCUMENT_BYTES 256
#define ROW_BYTES 640
#define NAME_BYTES 96
#define FNV_OFFSET 2166136261u
#define FNV_PRIME 16777619u

static const menu_label kPrompt = {"msg_save_destination_select", 1};

/** Appends a text as an XML element holds it. */
static size_t append_escaped(char *text, size_t length, size_t room, const char *plain)
{
    for (; *plain != '\0'; ++plain)
    {
        const char single[2] = {*plain, '\0'};
        const char *part = *plain == '&'   ? "&amp;"
                           : *plain == '<' ? "&lt;"
                           : *plain == '>' ? "&gt;"
                           : *plain == '"' ? "&quot;"
                                           : single;
        length = owns_text_append(text, length, room, part);
    }
    return length;
}

/** A row's attribute table: its icon and its name. */
static size_t append_table(char *text, size_t length, size_t room, uint32_t row,
                           const destination *where)
{
    char name[NAME_BYTES];
    destination_name(where, name, sizeof name);
    length = owns_text_append(text, length, room, "\t\t\t<Table key=\"" ROW_KEY);
    length = owns_text_put_decimal(text, length, room, row, 1);
    length = owns_text_append(text, length, room, "\">\n\t\t\t\t<Pair key=\"icon_rsc\"><String>");
    length =
        owns_text_append(text, length, room, where->kind == DESTINATION_USB ? USB_ICON : USER_ICON);
    length = owns_text_append(text, length, room,
                              "</String></Pair>\n\t\t\t\t<Pair key=\"title\"><String>");
    length = append_escaped(text, length, room, name);
    return owns_text_append(text, length, room, "</String></Pair>\n\t\t\t</Table>\n");
}

/** A row's item. */
static size_t append_item(char *text, size_t length, size_t room, uint32_t row)
{
    length = owns_text_append(text, length, room,
                              "\t\t\t<Item class=\"type:x-xmb/module-action\" key=\"" ROW_KEY);
    length = owns_text_put_decimal(text, length, room, row, 1);
    length = owns_text_append(text, length, room, "\" attr=\"" ROW_KEY);
    length = owns_text_put_decimal(text, length, room, row, 1);
    return owns_text_append(text, length, room, "\"/>\n");
}

/** The list file's text of the flow's destinations, on the VSH's heap; NULL without room. */
static char *document(const batch_flow *flow)
{
    const size_t room = DOCUMENT_BYTES + flow->destination_count * ROW_BYTES;
    char *text = (char *)vsh_new((unsigned int)room);
    if (text == NULL)
    {
        return NULL;
    }
    size_t length = owns_text_append(text, 0, room,
                                     "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                     "<XMBML version=\"1.0\">\n\t<View id=\"" VIEW_ID "\">\n"
                                     "\t\t<Attributes>\n");
    for (uint32_t row = 0; row < flow->destination_count; ++row)
    {
        length = append_table(text, length, room, row, &flow->destinations[row]);
    }
    length = owns_text_append(text, length, room, "\t\t</Attributes>\n\t\t<Items>\n");
    for (uint32_t row = 0; row < flow->destination_count; ++row)
    {
        length = append_item(text, length, room, row);
    }
    owns_text_append(text, length, room, "\t\t</Items>\n\t</View>\n</XMBML>\n");
    return text;
}

/** FNV-1a of a text, which names its file. */
static uint32_t text_hash(const char *text)
{
    uint32_t hash = FNV_OFFSET;
    for (; *text != '\0'; ++text)
    {
        hash = (hash ^ (uint8_t)*text) * FNV_PRIME;
    }
    return hash;
}

/**
 * Writes the rows' list file, in place of one the flow wrote before, and sets the flow's file and
 * address.
 * @return 0 when it was not written
 */
static int write_rows(batch_flow *flow)
{
    if (flow->destination_file[0] != '\0')
    {
        cellFsUnlink(flow->destination_file);
        flow->destination_file[0] = '\0';
    }
    char *text = document(flow);
    if (text == NULL)
    {
        return 0;
    }
    size_t length =
        owns_text_append(flow->destination_file, 0, sizeof flow->destination_file, FILE_START);
    length = owns_text_put_hex(flow->destination_file, length, text_hash(text));
    owns_text_append(flow->destination_file, length, sizeof flow->destination_file, FILE_END);
    const int written = owns_write_file(flow->destination_file, text);
    vsh_delete(text);
    if (!written)
    {
        owns_log("destinations not written");
        cellFsUnlink(flow->destination_file);
        flow->destination_file[0] = '\0';
        return 0;
    }
    length = owns_text_append(flow->uri, 0, sizeof flow->uri, URI_START);
    length = owns_text_append(flow->uri, length, sizeof flow->uri, flow->destination_file);
    owns_text_append(flow->uri, length, sizeof flow->uri, "#" VIEW_ID);
    return 1;
}

/** X on a destination. */
static void on_push(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    void *list = flow != NULL ? list_page_dialog_list(flow) : NULL;
    const int32_t row = list != NULL ? xmb_list_focused_index(list) : -1;
    if (row >= 0 && (uint32_t)row < flow->destination_count)
    {
        flow->chosen = flow->destinations[row];
        batch_menu_destination_chosen(flow);
    }
}

/** O on the chooser. */
static void on_back(void *item_data, void *user, void *unused)
{
    (void)item_data;
    (void)unused;
    batch_flow *flow = batch_flow_live(user);
    if (flow != NULL)
    {
        batch_menu_back(flow);
    }
}

int destination_page_open(batch_flow *flow)
{
    flow->step = BATCH_STEP_DESTINATION;
    flow->destination_count = destination_list(flow->destinations, DESTINATIONS_MAX);
    if (flow->destination_count == 0 || !write_rows(flow))
    {
        return 0;
    }
    list_page_show_panel(flow->view, 0);
    list_page_show_counts(flow->view, NULL);
    // The system's chooser lights none of its rows: its rows' focus is not watched.
    static const list_page_dialog_keys kKeys = {on_push, on_back, NULL, NULL, NULL, NULL, NULL};
    return list_page_open_dialog(flow, BATCH_DESTINATION_DIALOG, LIST_DIALOG_DESTINATIONS,
                                 menu_text(&kPrompt), &kKeys);
}
