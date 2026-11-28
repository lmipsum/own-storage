// SPDX-License-Identifier: GPL-3.0-or-later
// The XMB's info panel by a focused row (vshmain_ext.h), made as explore_plugin makes its own for
// its rows. explore_plugin makes its one only for lists of its own rows that show it, so the app's
// lists have none of it (measured): the launcher makes one of its own, on explore_plugin's pages,
// whose widgets go with those pages.

#ifndef OWNS_CONTENT_INFO_H
#define OWNS_CONTENT_INFO_H

// The panel's parts a save row fills (explore_plugin 0x11ec58, 0x11ecd4).
#define CONTENT_INFO_SUBTITLE_PART 3
#define CONTENT_INFO_DETAIL_PART 2

/** The explore_plugin pages a panel's widgets are on. */
typedef struct
{
    void *back;
    void *front;
} content_info_pages;

/**
 * A panel on explore_plugin's pages, laid out as for a save row.
 * @param made_on receives the pages it is on
 * @return NULL when explore_plugin or its pages are not there, or the VSH's heap had no room
 */
void *content_info_new(content_info_pages *made_on);

/**
 * Whether the pages a panel was made on are still explore_plugin's: a page rebuilt, or gone with
 * explore_plugin, took the panel's widgets with it.
 */
int content_info_pages_kept(const content_info_pages *made_on);

/**
 * Deletes a panel content_info_new made.
 * @param pages_alive 0 once its pages, and its widgets with them, are gone
 */
void content_info_delete(void *info, int pages_alive);

/**
 * Sets one of the panel's text parts from UTF-8.
 * @return 0 when the VSH's heap had no room, and the part is unchanged
 */
int content_info_set_utf8(void *info, int part, const char *text);

/** Clears the panel's images, as a save row does before it shows its texts. */
void content_info_clear_images(void *info);

#endif
