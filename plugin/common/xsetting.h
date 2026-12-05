// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's xsetting library, as the plugin modules import it by NID (stubs/xsetting/exports.yml):
// its table of the users' settings, which webMAN-MOD reaches as xsetting_CC56EB2D (its
// vsh/xregistry.h). Its entry 12 is GetCurrentUserNumber, which webMAN-MOD calls to find the
// logged-in user's home folder, as ps3_savedata_plugin and explore_plugin call it (+0x30); in
// vsh.self it returns the users' object's +4 (0x4873f8). And its table of the system's settings,
// xsetting_0AF1F161 there, whose entry 4 is GetEnterButtonAssign, which webMAN-MOD's VSH menus read
// to take O as X where O enters (its vsh_menu/slaunch pad.h: 0 swaps them).

#ifndef OWNS_XSETTING_H
#define OWNS_XSETTING_H

#include <stdint.h>

#define XSETTING_USERS_BEFORE_CURRENT 12
#define XSETTING_SYSTEM_BEFORE_ENTER 4

/** The users' settings table; only the entries used here are named. */
typedef struct
{
    void *unused[XSETTING_USERS_BEFORE_CURRENT];
    /** The logged-in user's number, as their /dev_hdd0/home/<8 digits> folder has it. */
    int32_t (*GetCurrentUserNumber)(void);
} xsetting_users_table;

/** The users' settings table. */
const xsetting_users_table *xsetting_users(void);

/** The system's settings table; only the entries used here are named. */
typedef struct
{
    void *unused[XSETTING_SYSTEM_BEFORE_ENTER];
    /** Sets 1 when X enters, 0 when O does. */
    int32_t (*GetEnterButtonAssign)(int32_t *assign);
} xsetting_system_table;

/** The system's settings table. */
const xsetting_system_table *xsetting_system(void);

#endif
