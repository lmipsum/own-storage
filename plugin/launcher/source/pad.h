// SPDX-License-Identifier: GPL-3.0-or-later
// The Triangle button and the button that enters, read from the VSH's own copy of the pad state,
// so nothing is taken from the XMB's input. Where the VSH keeps that copy differs between firmware
// versions; it is found at run time by the code of the VSH's pad poll, as sLaunch finds it.

#ifndef OWNS_PAD_H
#define OWNS_PAD_H

#include <stdint.h>

/** Where the VSH keeps its pad state; both zero when its code was not recognised. */
typedef struct
{
    /** The last CellPadData the VSH read. */
    uint32_t data;
    /** The word of the buttons held, DIGITAL1 | DIGITAL2 << 8. */
    uint32_t held;
    /** The enter button's bit in DIGITAL2, as the system's settings have it (pad_read_settings). */
    uint32_t enter;
} vsh_pad;

/** Finds the VSH's pad state; reads the VSH's code, so it is slow and done once. */
vsh_pad pad_find(void);

/**
 * Reads which button enters, X or O, from the system's settings, which the user may change while
 * the launcher runs; once a round is enough, not each poll.
 */
void pad_read_settings(vsh_pad *pad);

/** Whether the VSH's pad state was found; without it no button ever reads as pressed. */
int pad_found(const vsh_pad *pad);

/** A button the launcher watches. */
enum pad_button
{
    PAD_TRIANGLE,
    /** X, or O where the system's settings have O enter. */
    PAD_ENTER,
};

/**
 * Whether a button went down since the last call.
 * @param was_down the button's state at the last call; updated
 */
int pad_pressed(const vsh_pad *pad, enum pad_button button, int *was_down);

#endif
