// SPDX-License-Identifier: GPL-3.0-or-later
// Stands in for plugin/common/vsh_types.h, whose VSH types only the console's 32-bit pointers
// fit: the tested code takes only the VSH's allocator from it (Stubs.h).
#ifndef OWNS_VSH_TYPES_H
#define OWNS_VSH_TYPES_H

void *vsh_new(unsigned int size);
void vsh_delete(void *block);

#endif
