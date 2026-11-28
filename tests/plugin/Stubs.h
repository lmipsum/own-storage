// SPDX-License-Identifier: GPL-3.0-or-later
// The console's file calls and the VSH's allocator for the plugins' code on the PC, with what a
// test needs to see: a console path such as /dev_hdd0/... is a file under a folder of the PC's,
// reads can come in small parts, and the allocator counts its blocks and bytes.
#ifndef OWNS_TEST_STUBS_H
#define OWNS_TEST_STUBS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    /** The PC folder console paths are under. */
    void stub_fs_set_root(const char *root);

    /** The most bytes a read gives at once; 0 for as many as asked. */
    void stub_fs_set_read_cap(size_t bytes);

    /** Files opened since the program started. */
    int stub_fs_opens(void);

    /** Files opened and not closed. */
    int stub_fs_open_files(void);

    /** Blocks of the VSH's allocator not freed. */
    int stub_heap_blocks(void);

    /** The bytes the VSH's allocator has out. */
    size_t stub_heap_bytes(void);

    /** The most bytes the VSH's allocator had out at once since the last reset; resets it. */
    size_t stub_heap_take_peak(void);

#ifdef __cplusplus
}
#endif

#endif
