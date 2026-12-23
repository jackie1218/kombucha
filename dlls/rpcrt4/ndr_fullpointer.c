/*
 * Full Pointer Translation Routines
 *
 * Copyright 2006 Robert Shearman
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

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>

#include "windef.h"
#include "winbase.h"
#include "rpc.h"
#include "rpcndr.h"

#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(rpc);

struct full_ptr_xlat_tables_internal
{
    FULL_PTR_XLAT_TABLES pub;
    unsigned char **DescriptionTable;
};

static inline ULONG full_ptr_hash(const void *ptr)
{
    ULONG_PTR h = (ULONG_PTR)ptr;
    h >>= 3;
    h ^= h >> 16;
    h *= 0x45d9f3bu;
    h ^= h >> 16;
    return (ULONG)h;
}

static BOOL alloc_refid_tables(PFULL_PTR_XLAT_TABLES pXlatTables, ULONG count)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;
    size_t count_sz = count;
    size_t elem_size = sizeof(void *) + sizeof(unsigned char *) + sizeof(unsigned char);
    size_t alloc_size;
    void **xlat_table;

    if (count_sz > SIZE_MAX / elem_size)
        return FALSE;

    alloc_size = count_sz * elem_size;
    xlat_table = calloc(1, alloc_size);

    if (!xlat_table)
        return FALSE;

    pXlatTables->RefIdToPointer.XlatTable = xlat_table;
    internal->DescriptionTable = (unsigned char **)(xlat_table + count);
    pXlatTables->RefIdToPointer.StateTable = (unsigned char *)(internal->DescriptionTable + count);
    pXlatTables->RefIdToPointer.NumberOfEntries = count;
    return TRUE;
}

PFULL_PTR_XLAT_TABLES WINAPI NdrFullPointerXlatInit(ULONG NumberOfPointers,
                                                    XLAT_SIDE XlatSide)
{
    ULONG NumberOfBuckets;
    size_t buckets;
    struct full_ptr_xlat_tables_internal *internal;
    FULL_PTR_XLAT_TABLES *pXlatTables;

    TRACE("(%ld, %d)\n", NumberOfPointers, XlatSide);

    if (!NumberOfPointers) NumberOfPointers = 512;
    NumberOfBuckets = 16;
    while (NumberOfBuckets < NumberOfPointers && NumberOfBuckets < 0x40000000u)
        NumberOfBuckets <<= 1;

    buckets = NumberOfBuckets;
    if (buckets > (SIZE_MAX - sizeof(*internal)) / sizeof(FULL_PTR_TO_REFID_ELEMENT *))
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return NULL;
    }

    internal = calloc(1, sizeof(*internal) + buckets * sizeof(FULL_PTR_TO_REFID_ELEMENT *));
    if (!internal)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return NULL;
    }

    pXlatTables = &internal->pub;

    if (!alloc_refid_tables(pXlatTables, NumberOfPointers))
    {
        free(internal);
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return NULL;
    }

    TRACE("NumberOfBuckets = %ld\n", NumberOfBuckets);
    pXlatTables->PointerToRefId.XlatTable = (FULL_PTR_TO_REFID_ELEMENT **)(internal + 1);
    pXlatTables->PointerToRefId.NumberOfBuckets = NumberOfBuckets;
    pXlatTables->PointerToRefId.HashMask = NumberOfBuckets - 1;

    pXlatTables->NextRefId = 1;
    pXlatTables->XlatSide = XlatSide;

    return pXlatTables;
}

void WINAPI NdrFullPointerXlatFree(PFULL_PTR_XLAT_TABLES pXlatTables)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;
    ULONG i;

    TRACE("(%p)\n", pXlatTables);

    if (!pXlatTables)
        return;

    /* free the entries in the table */
    for (i = 0; i < pXlatTables->PointerToRefId.NumberOfBuckets; i++)
    {
        PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;
        for (XlatTableEntry = pXlatTables->PointerToRefId.XlatTable[i];
            XlatTableEntry; )
        {
            PFULL_PTR_TO_REFID_ELEMENT Next = XlatTableEntry->Next;
            free(XlatTableEntry);
            XlatTableEntry = Next;
        }
    }

    free(pXlatTables->RefIdToPointer.XlatTable);
    free(internal);
}

static void expand_pointer_table_if_necessary(PFULL_PTR_XLAT_TABLES pXlatTables, ULONG RefId)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;

    if (RefId >= pXlatTables->RefIdToPointer.NumberOfEntries)
    {
        ULONG old_count = pXlatTables->RefIdToPointer.NumberOfEntries;
        ULONG new_count;
        void **old_xlat = pXlatTables->RefIdToPointer.XlatTable;
        unsigned char **old_desc = internal->DescriptionTable;
        unsigned char *old_state = pXlatTables->RefIdToPointer.StateTable;

        if (RefId >= 0x80000000u)
            return;
        new_count = RefId * 2;

        if (!alloc_refid_tables(pXlatTables, new_count))
        {
            free(old_xlat);
            pXlatTables->RefIdToPointer.XlatTable = NULL;
            pXlatTables->RefIdToPointer.StateTable = NULL;
            internal->DescriptionTable = NULL;
            pXlatTables->RefIdToPointer.NumberOfEntries = 0;
            return;
        }
        if (old_count && old_xlat)
        {
            memcpy(pXlatTables->RefIdToPointer.XlatTable, old_xlat, old_count * sizeof(void *));
            memcpy(internal->DescriptionTable, old_desc, old_count * sizeof(unsigned char *));
            memcpy(pXlatTables->RefIdToPointer.StateTable, old_state, old_count);
        }
        free(old_xlat);
    }
}

int WINAPI NdrFullPointerQueryPointer(PFULL_PTR_XLAT_TABLES pXlatTables,
                                      void *pPointer, unsigned char *pDescription,
                                      unsigned char QueryType, ULONG *pRefId)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;
    ULONG Hash;
    PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;

    TRACE("(%p, %p, %p, %d, %p)\n", pXlatTables, pPointer, pDescription, QueryType, pRefId);

    if (!pPointer)
    {
        if (pRefId) *pRefId = 0;
        return 1;
    }

    if (!pXlatTables)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return 0;
    }

    Hash = full_ptr_hash(pPointer);

    XlatTableEntry = pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask];
    for (; XlatTableEntry; XlatTableEntry = XlatTableEntry->Next)
        if (pPointer == XlatTableEntry->Pointer)
        {
            if (pRefId) *pRefId = XlatTableEntry->RefId;
            if (XlatTableEntry->State & QueryType)
                return 1;
            XlatTableEntry->State |= QueryType;
            return 0;
        }

    XlatTableEntry = malloc(sizeof(*XlatTableEntry));
    XlatTableEntry->Next = pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask];
    XlatTableEntry->Pointer = pPointer;
    XlatTableEntry->RefId = pXlatTables->NextRefId++;
    if (pRefId) *pRefId = XlatTableEntry->RefId;
    XlatTableEntry->State = QueryType;
    pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask] = XlatTableEntry;

    /* insert pointer into mapping table */
    expand_pointer_table_if_necessary(pXlatTables, XlatTableEntry->RefId);
    if (pXlatTables->RefIdToPointer.NumberOfEntries > XlatTableEntry->RefId)
    {
        pXlatTables->RefIdToPointer.XlatTable[XlatTableEntry->RefId] = pPointer;
        pXlatTables->RefIdToPointer.StateTable[XlatTableEntry->RefId] = QueryType;
        internal->DescriptionTable[XlatTableEntry->RefId] = pDescription;
    }

    return 0;
}

int WINAPI NdrFullPointerQueryRefId(PFULL_PTR_XLAT_TABLES pXlatTables,
                                    ULONG RefId, unsigned char QueryType,
                                    void **ppPointer, unsigned char **ppDescription)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;

    TRACE("(%p, 0x%lx, %d, %p, %p)\n", pXlatTables, RefId, QueryType, ppPointer, ppDescription);

    if (!RefId)
        return 1;

    if (!pXlatTables)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return 0;
    }

    expand_pointer_table_if_necessary(pXlatTables, RefId);

    pXlatTables->NextRefId = max(RefId + 1, pXlatTables->NextRefId);

    if (pXlatTables->RefIdToPointer.NumberOfEntries > RefId)
    {
        if (ppPointer) *ppPointer = pXlatTables->RefIdToPointer.XlatTable[RefId];
        if (ppDescription) *ppDescription = internal->DescriptionTable[RefId];
        if (QueryType)
        {
            if (pXlatTables->RefIdToPointer.StateTable[RefId] & QueryType)
                return 1;
            pXlatTables->RefIdToPointer.StateTable[RefId] |= QueryType;
            return 0;
        }
        else
            return 0;
    }
    if (ppPointer) *ppPointer = NULL;
    if (ppDescription) *ppDescription = NULL;
    return 0;
}

void WINAPI NdrFullPointerInsertRefId(PFULL_PTR_XLAT_TABLES pXlatTables,
                                      ULONG RefId, unsigned char *pDescription, void *pPointer)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;
    ULONG Hash;
    PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;

    TRACE("(%p, 0x%lx, %p, %p)\n", pXlatTables, RefId, pDescription, pPointer);

    if (!pXlatTables)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return;
    }

    Hash = full_ptr_hash(pPointer);

    XlatTableEntry = malloc(sizeof(*XlatTableEntry));
    XlatTableEntry->Next = pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask];
    XlatTableEntry->Pointer = pPointer;
    XlatTableEntry->RefId = RefId;
    XlatTableEntry->State = 0;
    pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask] = XlatTableEntry;

    /* insert pointer into mapping table */
    expand_pointer_table_if_necessary(pXlatTables, RefId);
    if (pXlatTables->RefIdToPointer.NumberOfEntries > RefId)
    {
        pXlatTables->RefIdToPointer.XlatTable[XlatTableEntry->RefId] = pPointer;
        internal->DescriptionTable[XlatTableEntry->RefId] = pDescription;
    }
}

int WINAPI NdrFullPointerFree(PFULL_PTR_XLAT_TABLES pXlatTables, void *Pointer)
{
    ULONG Hash;
    PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;
    ULONG RefId = 0;

    TRACE("(%p, %p)\n", pXlatTables, Pointer);

    if (!Pointer)
        return 1;

    Hash = full_ptr_hash(Pointer);

    XlatTableEntry = pXlatTables->PointerToRefId.XlatTable[Hash & pXlatTables->PointerToRefId.HashMask];
    for (; XlatTableEntry; XlatTableEntry = XlatTableEntry->Next)
        if (Pointer == XlatTableEntry->Pointer)
        {
            if (XlatTableEntry->State & 0x20)
                return 0;
            XlatTableEntry->State |= 0x20;
            RefId = XlatTableEntry->RefId;
            break;
        }

    if (!XlatTableEntry)
        return 0;

    if (pXlatTables->RefIdToPointer.NumberOfEntries > RefId)
    {
        pXlatTables->RefIdToPointer.StateTable[RefId] |= 0x20;
        return 1;
    }

    return 0;
}
