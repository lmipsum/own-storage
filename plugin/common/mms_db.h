// SPDX-License-Identifier: GPL-3.0-or-later
// The VSH's database of what the XMB lists, as the save menu imports it by NID
// (stubs/mms_db/exports.yml, stubs/x3/exports.yml): its xCB interface, a table of function
// descriptors (save_query.c), got with x3's core interface and given back once used. The names
// are as webMAN-MOD's vsh/mms_db.h and vsh/x3.h list them (GPL-3.0).

#ifndef OWNS_MMS_DB_H
#define OWNS_MMS_DB_H

/** x3's core interface, which the database's interface is got with. */
const void *xCore_GetInterface(void);

/** The database's xCB interface, outside a game; NULL when there is none. */
const void *const *xCB_GetInterface(const void *core);

/** Gives back the interface xCB_GetInterface gave. */
int xCB_ReleaseInterface(void);

#endif
