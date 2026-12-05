// SPDX-License-Identifier: GPL-3.0-or-later
// The system's "Options" guide by a focused XMB row that has a Triangle menu: xmb_plugin shows it a
// second after a row asks for it, in the VSH's operation guide box, for three seconds.

#ifndef OWNS_OPTION_GUIDE_H
#define OWNS_OPTION_GUIDE_H

/**
 * Asks xmb_plugin for the guide of the row the focus just moved to, as explore_plugin asks for its
 * own rows', or for none, which drops one asked for or shown.
 */
void option_guide_ask(int shown);

#endif
