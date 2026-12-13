/*
 * Chakra JavaScript Engine - MemProtectHeap & RecyclerNativeHeap APIs
 *
 * Copyright 2026 Wine Contributors
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "chakra_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(chakra);

struct mem_protect_heap
{
    HANDLE heap;
    SIZE_T reported_size;
};

struct weak_ref_entry
{
    void *target;
};

/* MemProtectHeap* APIs */

void * WINAPI MemProtectHeapCreate(void *a, void *b)
{
    struct mem_protect_heap *h;
    TRACE("(%p, %p)\n", a, b);
    h = chakra_alloc(sizeof(*h));
    if (!h) return NULL;
    h->heap = HeapCreate(0, 0, 0);
    if (!h->heap)
    {
        chakra_free(h);
        return NULL;
    }
    return h;
}

BOOL WINAPI MemProtectHeapDestroy(void *heap)
{
    struct mem_protect_heap *h = heap;
    BOOL ret;
    TRACE("(%p)\n", heap);
    if (!h) return FALSE;
    ret = HeapDestroy(h->heap);
    chakra_free(h);
    return ret;
}

void * WINAPI MemProtectHeapRootAlloc(void *heap, SIZE_T size)
{
    struct mem_protect_heap *h = heap;
    HANDLE hh = h ? h->heap : GetProcessHeap();
    return HeapAlloc(hh, HEAP_ZERO_MEMORY, size ? size : 1);
}

void * WINAPI MemProtectHeapRootAllocLeaf(void *heap, SIZE_T size)
{
    return MemProtectHeapRootAlloc(heap, size);
}

void * WINAPI MemProtectHeapRootRealloc(void *heap, void *ptr, SIZE_T size)
{
    struct mem_protect_heap *h = heap;
    HANDLE hh = h ? h->heap : GetProcessHeap();
    if (!ptr) return HeapAlloc(hh, HEAP_ZERO_MEMORY, size ? size : 1);
    return HeapReAlloc(hh, HEAP_ZERO_MEMORY, ptr, size ? size : 1);
}

void * WINAPI MemProtectHeapRootReallocLeaf(void *heap, void *ptr, SIZE_T size)
{
    return MemProtectHeapRootRealloc(heap, ptr, size);
}

BOOL WINAPI MemProtectHeapUnrootAndZero(void *heap, void *ptr)
{
    struct mem_protect_heap *h = heap;
    HANDLE hh = h ? h->heap : GetProcessHeap();
    SIZE_T sz;
    if (!ptr) return TRUE;
    sz = HeapSize(hh, 0, ptr);
    if (sz != (SIZE_T)-1 && sz)
        memset(ptr, 0, sz);
    return HeapFree(hh, 0, ptr);
}

SIZE_T WINAPI MemProtectHeapMemSize(void *heap, void *ptr, SIZE_T *out_size)
{
    struct mem_protect_heap *h = heap;
    HANDLE hh = h ? h->heap : GetProcessHeap();
    SIZE_T sz = ptr ? HeapSize(hh, 0, ptr) : 0;
    if (sz == (SIZE_T)-1) sz = 0;
    if (out_size) *out_size = sz;
    return sz;
}

BOOL WINAPI MemProtectHeapIsValidObject(void *heap, void *ptr)
{
    TRACE("(%p, %p)\n", heap, ptr);
    return ptr != NULL;
}

BOOL WINAPI MemProtectHeapAddRootSection(void *heap, void *section)
{
    TRACE("(%p, %p)\n", heap, section);
    return TRUE;
}

BOOL WINAPI MemProtectHeapRemoveRootSection(void *heap, void *section)
{
    TRACE("(%p, %p)\n", heap, section);
    return TRUE;
}

BOOL WINAPI MemProtectHeapCollect(void *heap, DWORD flags)
{
    TRACE("(%p, %#lx)\n", heap, flags);
    return TRUE;
}

void WINAPI MemProtectHeapDisableCollection(void *heap)
{
    TRACE("(%p)\n", heap);
}

void WINAPI MemProtectHeapSynchronizeWithCollector(void *heap)
{
    TRACE("(%p)\n", heap);
}

SIZE_T WINAPI MemProtectHeapReportHeapSize(void *heap)
{
    struct mem_protect_heap *h = heap;
    TRACE("(%p)\n", heap);
    return h ? h->reported_size : 0;
}

BOOL WINAPI MemProtectHeapProtectCurrentThread(void *heap, void *a, DWORD flags)
{
    TRACE("(%p, %p, %#lx)\n", heap, a, flags);
    return TRUE;
}

BOOL WINAPI MemProtectHeapUnprotectCurrentThread(void *heap)
{
    TRACE("(%p)\n", heap);
    return TRUE;
}

void WINAPI MemProtectHeapNotifyCurrentThreadDetach(void *heap)
{
    TRACE("(%p)\n", heap);
}

/* RecyclerNativeHeap* APIs */

void * WINAPI RecyclerNativeHeapAllocLeaf(void *recycler, SIZE_T size)
{
    return chakra_alloc(size);
}

void * WINAPI RecyclerNativeHeapAllocLeafFinalized(void *recycler, SIZE_T size)
{
    return chakra_alloc(size);
}

void * WINAPI RecyclerNativeHeapAllocTraced(void *recycler, SIZE_T size)
{
    return chakra_alloc(size);
}

void * WINAPI RecyclerNativeHeapAllocTracedFinalized(void *recycler, SIZE_T size)
{
    return chakra_alloc(size);
}

void WINAPI RecyclerNativeHeapAddExternalMemoryUsage(void *recycler, SIZE_T size)
{
    TRACE("(%p, %Iu)\n", recycler, size);
}

BOOL WINAPI RecyclerNativeHeapCollectGarbageInThread(void *recycler, DWORD flags)
{
    TRACE("(%p, %#lx)\n", recycler, flags);
    return TRUE;
}

HRESULT WINAPI RecyclerNativeHeapCreateWeakReference(void *recycler, void *target, void **weak_ref)
{
    struct weak_ref_entry *e;
    TRACE("(%p, %p, %p)\n", recycler, target, weak_ref);
    if (!weak_ref) return E_INVALIDARG;
    e = chakra_alloc(sizeof(*e));
    if (!e) return E_OUTOFMEMORY;
    e->target = target;
    *weak_ref = e;
    return S_OK;
}

void * WINAPI RecyclerNativeHeapGetStrongReference(void *recycler, void *weak_ref)
{
    struct weak_ref_entry *e = weak_ref;
    TRACE("(%p, %p)\n", recycler, weak_ref);
    return e ? e->target : NULL;
}

void * WINAPI RecyclerNativeHeapGetRealAddressFromInterior(void *recycler, void *interior)
{
    TRACE("(%p, %p)\n", recycler, interior);
    return interior;
}

BOOL WINAPI RecyclerNativeHeapHasWeakReferenceCleanupOccurred(void *recycler, void *weak_ref)
{
    TRACE("(%p, %p)\n", recycler, weak_ref);
    return FALSE;
}

HRESULT WINAPI RecyclerNativeHeapRootAddRef(void *recycler, void *obj, DWORD *count)
{
    TRACE("(%p, %p, %p)\n", recycler, obj, count);
    if (count) *count = 1;
    return S_OK;
}

HRESULT WINAPI RecyclerNativeHeapRootRelease(void *recycler, void *obj, DWORD *count)
{
    TRACE("(%p, %p, %p)\n", recycler, obj, count);
    if (count) *count = 0;
    return S_OK;
}
