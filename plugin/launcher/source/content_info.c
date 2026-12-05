// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.88) makes its vsh::ContentInfo on 0x104 bytes of the VSH's heap with the flags
// 0x100 and its pages expage_explore_bg and expage_explore_fg (0x73b9c); its save rows' delegate
// sets layout 4 on it (0x11e1f8) and clears the images of parts 4, 1 and 0 before it shows the
// texts (0x11ed04..0x11ed8c); it deletes the panel telling whether expage_explore_fg is still
// there (0x73ad8).
#include "content_info.h"

#include <stddef.h>

#include "paf.h"
#include "vsh_types.h"
#include "vshmain_ext.h"
#include "widget_text.h"

#define CONTENT_INFO_BYTES 0x104
#define CONTENT_INFO_FLAGS 0x100
#define SAVE_ROW_LAYOUT 4
#define BACK_PAGE "expage_explore_bg"
#define FRONT_PAGE "expage_explore_fg"

static const int kClearedImageParts[] = {4, 1, 0};

/** explore_plugin's pages now; NULL ones when it or they are not there. */
static content_info_pages explore_pages(void)
{
    const int explore = View_Find("explore_plugin");
    const content_info_pages pages = {explore != 0 ? View_PageRoot(explore, BACK_PAGE) : NULL,
                                      explore != 0 ? View_PageRoot(explore, FRONT_PAGE) : NULL};
    return pages;
}

void *content_info_new(content_info_pages *made_on)
{
    *made_on = explore_pages();
    void *info =
        made_on->back != NULL && made_on->front != NULL ? vsh_new(CONTENT_INFO_BYTES) : NULL;
    if (info != NULL)
    {
        ContentInfo_ctor(info, CONTENT_INFO_FLAGS, made_on->back, made_on->front);
        ContentInfo_SetLayout(info, SAVE_ROW_LAYOUT);
    }
    return info;
}

int content_info_pages_kept(const content_info_pages *made_on)
{
    const content_info_pages now = explore_pages();
    return now.back == made_on->back && now.front == made_on->front;
}

void content_info_delete(void *info, int pages_alive)
{
    ContentInfo_Destroy(info, pages_alive);
}

/** The panel's SetText, as wstring_set_utf8 hands texts on. */
static void set_text(void *info, int part, const vsh_wstring *text)
{
    ContentInfo_SetText(info, text, part);
}

int content_info_set_utf8(void *info, int part, const char *text)
{
    return wstring_set_utf8(set_text, info, part, text);
}

void content_info_clear_images(void *info)
{
    // A paf surface reference holding no surface.
    const void *const none = NULL;
    for (size_t i = 0; i < sizeof kClearedImageParts / sizeof kClearedImageParts[0]; ++i)
    {
        ContentInfo_SetTexture(info, &none, kClearedImageParts[i]);
    }
}
