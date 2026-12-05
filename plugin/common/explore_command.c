// SPDX-License-Identifier: GPL-3.0-or-later
#include "explore_command.h"

#include <stddef.h>

#include "paf.h"
#include "vtable.h"

#define EXEC_COMMAND_ENTRY 6
#define CODE_ENTRY 1
#define CODE_ENTRY_TRACED 0x31b14u
#define OPCODE_MASK 0xffff0000u

const void *const *explore_interface(int id)
{
    const int explore = View_Find("explore_plugin");
    return explore != 0 ? (const void *const *)plugin_GetInterface(explore, id) : NULL;
}

const uint32_t *explore_code(uint32_t traced)
{
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    // A function pointer is its descriptor, whose first word is the code.
    const uint32_t *entry = entries != NULL ? (const uint32_t *)entries[CODE_ENTRY] : NULL;
    return entry != NULL ? (const uint32_t *)(uintptr_t)(traced + entry[0] - CODE_ENTRY_TRACED)
                         : NULL;
}

uint32_t explore_loaded_address(const uint32_t *function, uint32_t lis_at, uint32_t lis_opcode,
                                uint32_t lwz_at, uint32_t lwz_opcode)
{
    const uint32_t lis = object_word(function, lis_at);
    const uint32_t lwz = object_word(function, lwz_at);
    if ((lis & OPCODE_MASK) != lis_opcode || (lwz & OPCODE_MASK) != lwz_opcode)
    {
        return 0;
    }
    return (lis << 16) + (uint32_t)(int32_t)(int16_t)(lwz & 0xffffu);
}

int explore_command(const char *command)
{
    typedef int (*exec_command)(const char *command, void *callback, int argument);
    const void *const *entries = explore_interface(EXPLORE_INTERFACE);
    const exec_command exec =
        entries != NULL ? (exec_command)entries[EXEC_COMMAND_ENTRY] : (exec_command)NULL;
    return exec != NULL && exec(command, NULL, 0) != 0;
}
