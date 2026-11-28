// SPDX-License-Identifier: GPL-3.0-or-later
// What a row of the system's database tells of its save, as explore_plugin's list dialog hands the
// row's data to its callbacks: its attributes by their keys, as ps3_savedata_plugin reads them;
// and the row's widget built and let go through the data, as ps3_savedata_plugin has them.

#ifndef OWNS_ROW_DATA_H
#define OWNS_ROW_DATA_H

#include <stddef.h>
#include <stdint.h>

// The attributes read here, by the keys of the system's database.
#define ROW_DATA_FILE_NAME "Ps3SaveData:Common.fileName"
#define ROW_DATA_SUBTITLE "Ps3SaveData:Ps3SaveData.subTitle"
#define ROW_DATA_DETAIL "Ps3SaveData:Ps3SaveData.detail"

/**
 * A text attribute of a row's data, UTF-8, which lasts as long as the row's data.
 * @return NULL when the data has none of the key
 */
const char *row_data_text(void *item_data, const char *key);

/**
 * When the save was stored, as the system shows it on its pages: its database's time, UTC, in the
 * console's time zone and the system's form of a date and time (paf::DateTime::Format "%c").
 * @param units receives it, UTF-16, NUL-ended
 * @return 0 when the data has no valid time, and the units are empty
 */
int row_data_date(void *item_data, unsigned short *units, size_t room);

/**
 * The save's size in kilobytes, as its database has it (Common.size).
 * @return 0 when the data has none
 */
int row_data_kilobytes(void *item_data, uint32_t *kilobytes);

/**
 * Whether the save cannot be copied, as ps3_savedata_plugin's Copy Multiple tells (its 0x13430):
 * its game forbids it (the attribute's lowest bit), or the save is broken.
 */
int row_data_cannot_copy(void *item_data);

/**
 * Builds a save's row of the user's saves as ps3_savedata_plugin's row callback does (its
 * 0x206d4): for a row of the savedata classes, through its data's interface 0x5f4253f120862463:
 * vtable +0x38, then +8 with the row's PhXmItem, the view's heap and the pool its icon is made in
 * (explore_plugin's list-dialog builder, its 0x11f2d0).
 * @return 0 when the row is of no savedata class, and is left as it is
 */
int row_data_build(void *item_data, void *item, void *heap, void *pool);

/** Lets a built row go, as ps3_savedata_plugin's row callback does (its 0x20600). */
void row_data_release(void *built, void *item);

#endif
