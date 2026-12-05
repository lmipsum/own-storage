// SPDX-License-Identifier: GPL-3.0-or-later
// explore_plugin (4.88), as the focus moves to a row (0x4d6dc): the row's delegate's option text
// (its savedata delegate's 0x11ce50: explore_plugin's msg_option_with_icon, 0x72b74), or an empty
// text, goes to entry 22 of xmb_plugin's interface 'XMB2'. xmb_plugin (its 0x5450, 0x99e4) drops
// the guide it shows, keeps the text and, a second later (timer 0x138d), shows it with vshcommon's
// operation guide (F55812AE, then F1918912 for 3 s) when the text is not empty. Measured: the guide
// shows 1.0-1.2 s after the focus moved and goes 3.4 s later. The entry is called only once its
// code is the traced one, within xmb_plugin's code as its first entry's is.
#include "option_guide.h"

#include <stddef.h>
#include <stdint.h>

#include "owns_log.h"
#include "paf.h"

#define XMB_INTERFACE 0x584d4232
#define FIRST_ENTRY 0
#define SET_GUIDE_ENTRY 22
#define OPTION_TEXT "msg_option_with_icon"
// xmb_plugin's code is far smaller than this; both entries are in it.
#define CODE_SPAN 0x40000u
#define WHOLE 0xffffffffu
#define IMMEDIATE 0xffff0000u
#define BRANCH 0xfc000003u

typedef struct
{
    uint32_t word;
    uint32_t mask;
} code_word;

/** A function descriptor, as PPU function pointers point to: code address and TOC. */
typedef struct
{
    uint32_t code;
    uint32_t toc;
} function_descriptor;

// xmb_plugin 0x5450: lis r9; mflr r0; stdu r1,-0x70(r1); std r0,0x80(r1); mr r4,r3;
// lwz r3,(r9); bl 0x99e4.
static const code_word kSetGuide[] = {
    {0x3d200000u, IMMEDIATE}, {0x7c0802a6u, WHOLE},     {0xf821ff91u, WHOLE},  {0xf8010080u, WHOLE},
    {0x7c641b78u, WHOLE},     {0x80690000u, IMMEDIATE}, {0x48000001u, BRANCH},
};

/** The guide's entry of xmb_plugin's interface, when its code is the traced one; NULL else. */
static const function_descriptor *set_guide_entry(void)
{
    const int xmb = View_Find("xmb_plugin");
    const function_descriptor *const *entries =
        xmb != 0 ? (const function_descriptor *const *)plugin_GetInterface(xmb, XMB_INTERFACE)
                 : NULL;
    const function_descriptor *first = entries != NULL ? entries[FIRST_ENTRY] : NULL;
    const function_descriptor *entry = entries != NULL ? entries[SET_GUIDE_ENTRY] : NULL;
    if (first == NULL || entry == NULL || (entry->code & 3u) != 0 ||
        entry->code - first->code + CODE_SPAN > 2 * CODE_SPAN)
    {
        return NULL;
    }
    for (size_t i = 0; i < sizeof kSetGuide / sizeof kSetGuide[0]; ++i)
    {
        const uint32_t word =
            *(const volatile uint32_t *)(uintptr_t)(entry->code + 4 * (uint32_t)i);
        if ((word & kSetGuide[i].mask) != kSetGuide[i].word)
        {
            owns_log("xmb_plugin's option guide not as traced");
            return NULL;
        }
    }
    return entry;
}

void option_guide_ask(int shown)
{
    static const unsigned short kNone[] = {0};
    const int explore = View_Find("explore_plugin");
    const unsigned short *text =
        shown && explore != 0 ? View_GetString(explore, OPTION_TEXT) : kNone;
    const function_descriptor *entry = set_guide_entry();
    if (entry == NULL || text == NULL)
    {
        return;
    }
    typedef void (*set_guide)(const unsigned short *text);
    ((set_guide)(const void *)entry)(text);
}
