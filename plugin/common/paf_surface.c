// SPDX-License-Identifier: GPL-3.0-or-later
// As ps3_savedata_plugin (4.82/4.88) handles them: a reference is counted at the object's +4
// under paf's lock, and the last one calls the object's deleting destructor, vtable +4 (its
// 0x13a34 and 0x13644); a page's pool is a GraphicsMemory area with a SurfacePool of 0x38 bytes
// over it, freed in the reverse order once the page is closed (its 0x333b0 and 0x33330).
#include "paf_surface.h"

#include <stddef.h>
#include <stdint.h>

#include "paf.h"
#include "vsh_types.h"
#include "vtable.h"

#define REFERENCE_COUNT 4
#define DELETING_DESTRUCTOR_SLOT 4
#define SURFACE_POOL_BYTES 0x38
// GraphicsMemory::Area::AllocFromHeap's other arguments, the system's values: the device type,
// then 3 and 0x10, whose meanings are not traced.
#define AREA_DEVICE 2
#define AREA_KIND 3
#define AREA_ALIGNMENT 0x10
#define POOL_FLAGS 0

/** Calls an object's deleting destructor. */
static void delete_object(void *object)
{
    typedef void (*destroy)(void *object);
    ((destroy)virtual_function(object, DELETING_DESTRUCTOR_SLOT))(object);
}

int surface_pool_create(surface_pool *pool, uint32_t bytes, const char *name)
{
    pool->area = GraphicsMemoryArea_AllocFromHeap(AREA_DEVICE, AREA_KIND, AREA_ALIGNMENT, bytes);
    if (pool->area == NULL)
    {
        return 0;
    }
    pool->pool = vsh_new(SURFACE_POOL_BYTES);
    if (pool->pool == NULL)
    {
        GraphicsMemoryArea_Free(pool->area);
        pool->area = NULL;
        return 0;
    }
    SurfacePool_ctor(pool->pool, pool->area, (int)bytes, name, POOL_FLAGS);
    return 1;
}

void surface_pool_free(surface_pool *pool)
{
    if (pool->pool != NULL)
    {
        delete_object(pool->pool);
        pool->pool = NULL;
    }
    if (pool->area != NULL)
    {
        GraphicsMemoryArea_Free(pool->area);
        pool->area = NULL;
    }
}

void surface_retain(void *surface)
{
    Surface_LockReferences();
    ++*(volatile int32_t *)((uintptr_t)surface + REFERENCE_COUNT);
    Surface_UnlockReferences();
}

void surface_release(void *surface)
{
    if (surface == NULL)
    {
        return;
    }
    Surface_LockReferences();
    const int32_t left = --*(volatile int32_t *)((uintptr_t)surface + REFERENCE_COUNT);
    Surface_UnlockReferences();
    if (left <= 0)
    {
        delete_object(surface);
    }
}
