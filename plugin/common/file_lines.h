// SPDX-License-Identifier: GPL-3.0-or-later
// A text file of the app's, read a line at a time and a part at a time: its row index and its list
// files grow with the saves in the cloud, and the VSH's heap is no place for one whole.

#ifndef OWNS_FILE_LINES_H
#define OWNS_FILE_LINES_H

#include <stddef.h>

// The longest line, with its NUL, that a file may have: far more than any the app writes.
#define FILE_LINE_MAX_BYTES 4096

/**
 * Takes a line, NUL-ended and without its line end; the line may be changed. A line too long to
 * hold (FILE_LINE_MAX_BYTES with its NUL) comes as NULL, of length 0: its text is skipped, and the
 * handler tells whether the file is still of use without it.
 * @return 1 to go on with the next line, 0 to stop
 */
typedef int (*file_line_handler)(char *line, size_t length, void *data);

/**
 * Passes each line of a file to a handler, in order; a line ends in "\n" or "\r\n", the last one
 * may end with the file.
 * @return 1 when the handler had every line; 0 when the file cannot be read, the heap has no room
 *         for the line, or the handler stopped
 */
int file_lines_read(const char *path, file_line_handler handler, void *data);

#endif
