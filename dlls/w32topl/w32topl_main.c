/*
 * Active Directory Topology Generator Library (w32topl.dll)
 * Allocator, exceptions, linked lists, iterators, and binary min-heaps
 *
 * Copyright 2026 Kombucha Contributors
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

#include "w32topl_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(w32topl);

/* Custom allocator hooks */
static TOPL_ALLOC_FUNC   g_topl_alloc;
static TOPL_REALLOC_FUNC g_topl_realloc;
static TOPL_FREE_FUNC    g_topl_free;

void *topl_alloc(size_t size)
{
    DWORD sz = size ? (DWORD)size : 1;
    if (g_topl_alloc)
        return g_topl_alloc(sz);
    return HeapAlloc(GetProcessHeap(), 0, sz);
}

void *topl_calloc(size_t size)
{
    void *ptr = topl_alloc(size);
    if (ptr && size)
        memset(ptr, 0, size);
    return ptr;
}

void *topl_realloc(void *ptr, size_t size)
{
    DWORD sz = size ? (DWORD)size : 1;
    if (!ptr)
        return topl_alloc(sz);
    if (g_topl_realloc)
        return g_topl_realloc(ptr, sz);
    return HeapReAlloc(GetProcessHeap(), 0, ptr, sz);
}

void topl_free(void *ptr)
{
    if (!ptr) return;
    if (g_topl_free)
        g_topl_free(ptr);
    else
        HeapFree(GetProcessHeap(), 0, ptr);
}

void WINAPI ToplSetAllocator(TOPL_ALLOC_FUNC pf_alloc, TOPL_REALLOC_FUNC pf_realloc,
                             TOPL_FREE_FUNC pf_free)
{
    TRACE("(%p, %p, %p)\n", pf_alloc, pf_realloc, pf_free);
    g_topl_alloc = pf_alloc;
    g_topl_realloc = pf_realloc;
    g_topl_free = pf_free;
}

void WINAPI ToplFree(void *ptr)
{
    TRACE("(%p)\n", ptr);
    topl_free(ptr);
}

BOOLEAN WINAPI ToplIsToplException(DWORD error_code)
{
    TRACE("(%#lx)\n", error_code);

    switch (error_code)
    {
    case TOPL_EX_OUT_OF_MEMORY:
    case TOPL_EX_WRONG_OBJECT:
    case TOPL_EX_INVALID_EDGE:
    case TOPL_EX_INVALID_VERTEX:
    case TOPL_EX_INVALID_ITERATOR:
    case TOPL_EX_INVALID_GRAPH:
    case TOPL_EX_SCHEDULE_ERROR:
    case TOPL_EX_CACHE_ERROR:
    case TOPL_EX_NEVER_SCHEDULE:
    case TOPL_EX_INVALID_SCHEDULE:
    case TOPL_EX_NULL_POINTER:
    case TOPL_EX_GRAPH_STATE_ERROR:
    case TOPL_EX_COLOR_VTX_ERROR:
    case TOPL_EX_ADD_EDGE_AFTER_SET:
    case TOPL_EX_TOO_FEW_VTX:
    case TOPL_EX_TOO_FEW_EDGES:
    case TOPL_EX_NONINTERSECTING_SCHEDULES:
    case TOPL_EX_INVALID_EDGE_SET:
        return TRUE;
    default:
        return FALSE;
    }
}

/* =========================================================================
 * Singly-linked List & Iterator
 * ========================================================================= */

TOPL_LIST WINAPI ToplListCreate(void)
{
    PTOPL_LIST_STRUCT list = topl_calloc(sizeof(*list));
    TRACE("() -> %p\n", list);
    if (!list) return NULL;
    list->ObjectType = eList;
    return list;
}

void WINAPI ToplListFree(TOPL_LIST list_arg, BOOLEAN recursive)
{
    PTOPL_LIST_STRUCT list = list_arg;
    PTOPL_LIST_ELEMENT cur, next;

    TRACE("(%p, %u)\n", list, recursive);
    if (!list || list->ObjectType != eList) return;

    if (recursive)
    {
        cur = list->head;
        while (cur)
        {
            next = cur->next;
            switch (cur->ObjectType)
            {
            case eEdge:
                ToplEdgeFree(cur);
                break;
            case eVertex:
                ToplVertexFree(cur);
                break;
            default:
                topl_free(cur);
                break;
            }
            cur = next;
        }
    }
    topl_free(list);
}

void WINAPI ToplListSetIter(TOPL_LIST list_arg, TOPL_ITERATOR iter_arg)
{
    PTOPL_LIST_STRUCT list = list_arg;
    PTOPL_ITERATOR_STRUCT iter = iter_arg;

    TRACE("(%p, %p)\n", list, iter);
    if (!list || list->ObjectType != eList || !iter || iter->ObjectType != eIterator)
        return;

    iter->current = list->head;
}

DWORD WINAPI ToplListNumberOfElements(TOPL_LIST list_arg)
{
    PTOPL_LIST_STRUCT list = list_arg;
    if (!list || list->ObjectType != eList) return 0;
    return list->count;
}

void WINAPI ToplListAddElem(TOPL_LIST list_arg, void *elem_arg)
{
    PTOPL_LIST_STRUCT list = list_arg;
    PTOPL_LIST_ELEMENT elem = elem_arg;

    TRACE("(%p, %p)\n", list, elem);
    if (!list || list->ObjectType != eList || !elem) return;

    elem->next = list->head;
    list->head = elem;
    list->count++;
}

void *WINAPI ToplListRemoveElem(TOPL_LIST list_arg, void *elem_arg)
{
    PTOPL_LIST_STRUCT list = list_arg;
    PTOPL_LIST_ELEMENT target = elem_arg;
    PTOPL_LIST_ELEMENT cur, prev = NULL;

    TRACE("(%p, %p)\n", list, target);
    if (!list || list->ObjectType != eList || !list->head)
        return NULL;

    if (!target)
    {
        cur = list->head;
        list->head = cur->next;
        cur->next = NULL;
        list->count--;
        return cur;
    }

    for (cur = list->head; cur; prev = cur, cur = cur->next)
    {
        if (cur == target)
        {
            if (prev)
                prev->next = cur->next;
            else
                list->head = cur->next;
            cur->next = NULL;
            list->count--;
            return cur;
        }
    }
    return NULL;
}

TOPL_ITERATOR WINAPI ToplIterCreate(void)
{
    PTOPL_ITERATOR_STRUCT iter = topl_calloc(sizeof(*iter));
    TRACE("() -> %p\n", iter);
    if (!iter) return NULL;
    iter->ObjectType = eIterator;
    return iter;
}

void WINAPI ToplIterFree(TOPL_ITERATOR iter_arg)
{
    PTOPL_ITERATOR_STRUCT iter = iter_arg;
    TRACE("(%p)\n", iter);
    if (!iter || iter->ObjectType != eIterator) return;
    topl_free(iter);
}

void *WINAPI ToplIterGetObject(TOPL_ITERATOR iter_arg)
{
    PTOPL_ITERATOR_STRUCT iter = iter_arg;
    if (!iter || iter->ObjectType != eIterator) return NULL;
    return iter->current;
}

void WINAPI ToplIterAdvance(TOPL_ITERATOR iter_arg)
{
    PTOPL_ITERATOR_STRUCT iter = iter_arg;
    if (!iter || iter->ObjectType != eIterator || !iter->current) return;
    iter->current = iter->current->next;
}

/* =========================================================================
 * Legacy Binary Min-Heap (ToplHeap*)
 * ========================================================================= */

typedef DWORD (WINAPI *TOPL_HEAP_KEY_FUNC)(void *);

typedef struct _TOPL_HEAP_INFO
{
    TOPL_OBJECT_TYPE ObjectType;
    void **data;
    ULONG count;
    ULONG capacity;
    TOPL_HEAP_KEY_FUNC key_func;
    void *extra;
} TOPL_HEAP_INFO, *PTOPL_HEAP_INFO;

static DWORD heap_key(const TOPL_HEAP_INFO *h, void *elem)
{
    if (h->key_func)
        return h->key_func(elem);
    return (DWORD)(DWORD_PTR)elem;
}

static void heap_sift_up(TOPL_HEAP_INFO *h, ULONG idx)
{
    while (idx > 0)
    {
        ULONG parent = (idx - 1) / 2;
        if (heap_key(h, h->data[idx]) < heap_key(h, h->data[parent]))
        {
            void *tmp = h->data[idx];
            h->data[idx] = h->data[parent];
            h->data[parent] = tmp;
            idx = parent;
        }
        else
            break;
    }
}

static void heap_sift_down(TOPL_HEAP_INFO *h, ULONG idx)
{
    for (;;)
    {
        ULONG left = 2 * idx + 1;
        ULONG right = 2 * idx + 2;
        ULONG smallest = idx;

        if (left < h->count && heap_key(h, h->data[left]) < heap_key(h, h->data[smallest]))
            smallest = left;
        if (right < h->count && heap_key(h, h->data[right]) < heap_key(h, h->data[smallest]))
            smallest = right;

        if (smallest == idx)
            break;

        {
            void *tmp = h->data[idx];
            h->data[idx] = h->data[smallest];
            h->data[smallest] = tmp;
        }
        idx = smallest;
    }
}

PTOPL_HEAP_INFO WINAPI ToplHeapCreate(ULONG initial_size, TOPL_HEAP_KEY_FUNC key_func, void *extra)
{
    PTOPL_HEAP_INFO h;
    ULONG cap = initial_size ? initial_size : 16;

    TRACE("(%lu, %p, %p)\n", initial_size, key_func, extra);

    h = topl_calloc(sizeof(*h));
    if (!h) return NULL;
    h->data = topl_calloc(cap * sizeof(void *));
    if (!h->data)
    {
        topl_free(h);
        return NULL;
    }
    h->ObjectType = eHeap;
    h->capacity = cap;
    h->key_func = key_func;
    h->extra = extra;
    return h;
}

void WINAPI ToplHeapDestroy(PTOPL_HEAP_INFO h)
{
    TRACE("(%p)\n", h);
    if (!h) return;
    topl_free(h->data);
    topl_free(h);
}

void WINAPI ToplHeapInsert(PTOPL_HEAP_INFO h, void *elem)
{
    TRACE("(%p, %p)\n", h, elem);
    if (!h || !elem) return;

    if (h->count >= h->capacity)
    {
        ULONG new_cap = h->capacity ? h->capacity * 2 : 16;
        void **new_data = topl_realloc(h->data, new_cap * sizeof(void *));
        if (!new_data) return;
        h->data = new_data;
        h->capacity = new_cap;
    }

    h->data[h->count] = elem;
    heap_sift_up(h, h->count);
    h->count++;
}

void *WINAPI ToplHeapExtractMin(PTOPL_HEAP_INFO h)
{
    void *min_elem;

    TRACE("(%p)\n", h);
    if (!h || h->count == 0) return NULL;

    min_elem = h->data[0];
    h->count--;
    if (h->count > 0)
    {
        h->data[0] = h->data[h->count];
        heap_sift_down(h, 0);
    }
    return min_elem;
}

BOOLEAN WINAPI ToplHeapIsEmpty(PTOPL_HEAP_INFO h)
{
    return (!h || h->count == 0) ? TRUE : FALSE;
}

BOOLEAN WINAPI ToplHeapIsElementOf(PTOPL_HEAP_INFO h, void *elem)
{
    ULONG i;
    if (!h || !elem) return FALSE;
    for (i = 0; i < h->count; i++)
    {
        if (h->data[i] == elem)
            return TRUE;
    }
    return FALSE;
}

/* =========================================================================
 * Spanning-Tree Indexed Binary Min-Heap (ToplSTHeap*)
 * ========================================================================= */

typedef int  (WINAPI *TOPL_STHEAP_COMP)(void *a, void *b, void *extra);
typedef int  (WINAPI *TOPL_STHEAP_GETLOC)(void *elem, void *extra);
typedef void (WINAPI *TOPL_STHEAP_SETLOC)(void *elem, int loc, void *extra);

typedef struct _TOPL_STHEAP
{
    void **data;      /* 1-indexed array: data[1..next_free-1] */
    DWORD max_size;
    DWORD next_free;
    TOPL_STHEAP_COMP comp;
    TOPL_STHEAP_GETLOC get_loc;
    TOPL_STHEAP_SETLOC set_loc;
    void *extra;
} TOPL_STHEAP, *PTOPL_STHEAP;

static void stheap_set_loc(PTOPL_STHEAP h, void *elem, int loc)
{
    if (h->set_loc)
        h->set_loc(elem, loc, h->extra);
}

static int stheap_get_loc(PTOPL_STHEAP h, void *elem)
{
    DWORD i;
    if (h->get_loc)
        return h->get_loc(elem, h->extra);
    for (i = 1; i < h->next_free; i++)
    {
        if (h->data[i] == elem)
            return (int)i;
    }
    return 0;
}

static int stheap_compare(PTOPL_STHEAP h, void *a, void *b)
{
    if (h->comp)
        return h->comp(a, b, h->extra);
    return (a < b) ? -1 : (a > b ? 1 : 0);
}

static void stheap_sift_up(PTOPL_STHEAP h, DWORD idx)
{
    while (idx > 1)
    {
        DWORD parent = idx / 2;
        if (stheap_compare(h, h->data[idx], h->data[parent]) < 0)
        {
            void *tmp = h->data[idx];
            h->data[idx] = h->data[parent];
            h->data[parent] = tmp;
            stheap_set_loc(h, h->data[idx], (int)idx);
            stheap_set_loc(h, h->data[parent], (int)parent);
            idx = parent;
        }
        else
            break;
    }
}

static void stheap_sift_down(PTOPL_STHEAP h, DWORD idx)
{
    for (;;)
    {
        DWORD left = idx * 2;
        DWORD right = idx * 2 + 1;
        DWORD smallest = idx;

        if (left < h->next_free && stheap_compare(h, h->data[left], h->data[smallest]) < 0)
            smallest = left;
        if (right < h->next_free && stheap_compare(h, h->data[right], h->data[smallest]) < 0)
            smallest = right;

        if (smallest == idx)
            break;

        {
            void *tmp = h->data[idx];
            h->data[idx] = h->data[smallest];
            h->data[smallest] = tmp;
            stheap_set_loc(h, h->data[idx], (int)idx);
            stheap_set_loc(h, h->data[smallest], (int)smallest);
        }
        idx = smallest;
    }
}

PTOPL_STHEAP WINAPI ToplSTHeapInit(DWORD max_size, TOPL_STHEAP_COMP comp,
                                   TOPL_STHEAP_GETLOC get_loc, TOPL_STHEAP_SETLOC set_loc,
                                   void *extra)
{
    PTOPL_STHEAP h;

    TRACE("(%lu, %p, %p, %p, %p)\n", max_size, comp, get_loc, set_loc, extra);

    h = topl_calloc(sizeof(*h));
    if (!h) return NULL;
    h->data = topl_calloc((max_size + 2) * sizeof(void *));
    if (!h->data)
    {
        topl_free(h);
        return NULL;
    }
    h->max_size = max_size;
    h->next_free = 1;
    h->comp = comp;
    h->get_loc = get_loc;
    h->set_loc = set_loc;
    h->extra = extra;
    return h;
}

void WINAPI ToplSTHeapDestroy(PTOPL_STHEAP h)
{
    TRACE("(%p)\n", h);
    if (!h) return;
    topl_free(h->data);
    topl_free(h);
}

void WINAPI ToplSTHeapAdd(PTOPL_STHEAP h, void *elem)
{
    DWORD idx;

    TRACE("(%p, %p)\n", h, elem);
    if (!h || !elem) return;

    if (h->next_free > h->max_size)
    {
        DWORD new_max = h->max_size ? h->max_size * 2 : 16;
        void **new_data = topl_realloc(h->data, (new_max + 2) * sizeof(void *));
        if (!new_data) return;
        h->data = new_data;
        h->max_size = new_max;
    }

    idx = h->next_free++;
    h->data[idx] = elem;
    stheap_set_loc(h, elem, (int)idx);
    stheap_sift_up(h, idx);
}

void *WINAPI ToplSTHeapExtractMin(PTOPL_STHEAP h)
{
    void *min_elem;

    TRACE("(%p)\n", h);
    if (!h || h->next_free <= 1) return NULL;

    min_elem = h->data[1];
    stheap_set_loc(h, min_elem, 0);
    h->next_free--;
    if (h->next_free > 1)
    {
        h->data[1] = h->data[h->next_free];
        stheap_set_loc(h, h->data[1], 1);
        stheap_sift_down(h, 1);
    }
    return min_elem;
}

void WINAPI ToplSTHeapCostReduced(PTOPL_STHEAP h, void *elem)
{
    int loc;

    TRACE("(%p, %p)\n", h, elem);
    if (!h || !elem) return;

    loc = stheap_get_loc(h, elem);
    if (loc > 1 && (DWORD)loc < h->next_free)
        stheap_sift_up(h, (DWORD)loc);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hinst);
    return TRUE;
}
