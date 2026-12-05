// SPDX-License-Identifier: GPL-3.0-or-later
#include "file_lines.h"

#include <cell/fs/cell_fs_file_api.h>
#include <stdint.h>

#include "owns_log.h"
#include "vsh_types.h"

// The bytes read from the file at a time.
#define PART_BYTES 1024

/** The line being put together, and whether it grew too long to hold. */
typedef struct
{
    char *text;
    size_t length;
    int too_long;
} line_state;

/** Ends the line before its line end and hands it over, or NULL for one too long; starts anew. */
static int hand_over(line_state *line, file_line_handler handler, void *data)
{
    int go_on;
    if (line->too_long)
    {
        owns_log("file line too long: skipped");
        go_on = handler(NULL, 0, data);
    }
    else
    {
        size_t length = line->length;
        if (length > 0 && line->text[length - 1] == '\r')
        {
            --length;
        }
        line->text[length] = '\0';
        go_on = handler(line->text, length, data);
    }
    line->length = 0;
    line->too_long = 0;
    return go_on;
}

/** Reads the file's lines into the line buffer, a part at a time, and hands each over. */
static int read_lines(int file, char *text, char *part, file_line_handler handler, void *data)
{
    line_state line = {text, 0, 0};
    for (;;)
    {
        uint64_t read = 0;
        if (cellFsRead(file, part, PART_BYTES, &read) != 0)
        {
            return 0;
        }
        if (read == 0)
        {
            return (line.length == 0 && !line.too_long) || hand_over(&line, handler, data);
        }
        for (uint64_t i = 0; i < read; ++i)
        {
            if (part[i] == '\n')
            {
                if (!hand_over(&line, handler, data))
                {
                    return 0;
                }
            }
            else if (line.length + 1 < FILE_LINE_MAX_BYTES)
            {
                line.text[line.length++] = part[i];
            }
            else
            {
                line.too_long = 1;
            }
        }
    }
}

int file_lines_read(const char *path, file_line_handler handler, void *data)
{
    int file;
    if (cellFsOpen(path, CELL_FS_O_RDONLY, &file, NULL, 0) != 0)
    {
        return 0;
    }
    char *buffer = (char *)vsh_new(FILE_LINE_MAX_BYTES + PART_BYTES);
    const int whole =
        buffer != NULL && read_lines(file, buffer, buffer + FILE_LINE_MAX_BYTES, handler, data);
    if (buffer != NULL)
    {
        vsh_delete(buffer);
    }
    cellFsClose(file);
    return whole;
}
