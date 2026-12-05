// SPDX-License-Identifier: GPL-3.0-or-later
#include "row_texts.h"

#include <stddef.h>

#include "owns_log.h"
#include "owns_text.h"
#include "save_batch.h"
#include "vsh_types.h"

/** What a read of the index makes: the save's texts in a block of their own, or NULL. */
typedef struct
{
    const char *name;
    row_texts *read;
} texts_read;

/** Copies a text after the block's last, and returns where it is. */
static const char *put_text(char **at, const char *text)
{
    const size_t bytes = owns_text_length(text) + 1;
    char *copy = *at;
    owns_text_append(copy, 0, bytes, text);
    *at += bytes;
    return copy;
}

/** A save's texts in one block, the texts after the struct; NULL when the heap has no room. */
static row_texts *make_texts(const char *name, const char *subtitle, const char *detail)
{
    const size_t bytes = sizeof(row_texts) + owns_text_length(name) + owns_text_length(subtitle) +
                         owns_text_length(detail) + 3;
    row_texts *texts = (row_texts *)vsh_new((unsigned int)bytes);
    if (texts == NULL)
    {
        return NULL;
    }
    char *at = (char *)(texts + 1);
    texts->name = put_text(&at, name);
    texts->subtitle = put_text(&at, subtitle);
    texts->detail = put_text(&at, detail);
    return texts;
}

/** Takes the save's texts from the index. */
static void keep_texts(const char *subtitle, const char *detail, void *data)
{
    texts_read *read = (texts_read *)data;
    read->read = make_texts(read->name, subtitle, detail);
}

/** Whether two texts are the same. */
static int same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b)
    {
        ++a;
        ++b;
    }
    return *a == *b;
}

const row_texts *row_texts_of(row_texts **kept, const char *name)
{
    if (*kept != NULL && same_text((*kept)->name, name))
    {
        return *kept;
    }
    texts_read read = {name, NULL};
    owns_log("row texts read from the index");
    save_batch_read_texts(name, keep_texts, &read);
    if (read.read == NULL)
    {
        return NULL;
    }
    row_texts_free(kept);
    *kept = read.read;
    return *kept;
}

int row_texts_keep(row_texts **kept, const char *name, const char *subtitle, const char *detail)
{
    row_texts *texts = make_texts(name, subtitle, detail);
    if (texts == NULL)
    {
        return 0;
    }
    row_texts_free(kept);
    *kept = texts;
    return 1;
}

void row_texts_free(row_texts **kept)
{
    if (*kept != NULL)
    {
        vsh_delete(*kept);
        *kept = NULL;
    }
}
