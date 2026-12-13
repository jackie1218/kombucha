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

PFULL_PTR_XLAT_TABLES WINAPI NdrFullPointerXlatInit(ULONG NumberOfPointers,
                                                    XLAT_SIDE XlatSide)
{
    ULONG NumberOfBuckets;
    struct full_ptr_xlat_tables_internal *internal = malloc(sizeof(*internal));
    FULL_PTR_XLAT_TABLES *pXlatTables;

    TRACE("(%ld, %d)\n", NumberOfPointers, XlatSide);

    if (!internal)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return NULL;
    }

    pXlatTables = &internal->pub;

    if (!NumberOfPointers) NumberOfPointers = 512;
    NumberOfBuckets = ((NumberOfPointers + 3) & ~3) - 1;

    pXlatTables->RefIdToPointer.XlatTable = calloc(NumberOfPointers, sizeof(void *));
    pXlatTables->RefIdToPointer.StateTable = calloc(NumberOfPointers, sizeof(unsigned char));
    pXlatTables->RefIdToPointer.NumberOfEntries = NumberOfPointers;
    internal->DescriptionTable = calloc(NumberOfPointers, sizeof(unsigned char *));

    TRACE("NumberOfBuckets = %ld\n", NumberOfBuckets);
    pXlatTables->PointerToRefId.XlatTable = calloc(NumberOfBuckets, sizeof(FULL_PTR_TO_REFID_ELEMENT *));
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
    free(pXlatTables->RefIdToPointer.StateTable);
    free(internal->DescriptionTable);
    free(pXlatTables->PointerToRefId.XlatTable);

    free(internal);
}

static void expand_pointer_table_if_necessary(PFULL_PTR_XLAT_TABLES pXlatTables, ULONG RefId)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;

    if (RefId >= pXlatTables->RefIdToPointer.NumberOfEntries)
    {
        ULONG old_count = pXlatTables->RefIdToPointer.NumberOfEntries;
        ULONG new_count = RefId * 2;

        pXlatTables->RefIdToPointer.XlatTable =
            realloc(pXlatTables->RefIdToPointer.XlatTable, sizeof(void *) * new_count);
        pXlatTables->RefIdToPointer.StateTable =
            realloc(pXlatTables->RefIdToPointer.StateTable, new_count);
        internal->DescriptionTable =
            realloc(internal->DescriptionTable, sizeof(unsigned char *) * new_count);
        if (!pXlatTables->RefIdToPointer.XlatTable || !pXlatTables->RefIdToPointer.StateTable ||
            !internal->DescriptionTable)
        {
            pXlatTables->RefIdToPointer.NumberOfEntries = 0;
            return;
        }
        memset(pXlatTables->RefIdToPointer.XlatTable + old_count, 0,
            (new_count - old_count) * sizeof(void *));
        memset(pXlatTables->RefIdToPointer.StateTable + old_count, 0,
            new_count - old_count);
        memset(internal->DescriptionTable + old_count, 0,
            (new_count - old_count) * sizeof(unsigned char *));
        pXlatTables->RefIdToPointer.NumberOfEntries = new_count;
    }
}

int WINAPI NdrFullPointerQueryPointer(PFULL_PTR_XLAT_TABLES pXlatTables,
                                      void *pPointer, unsigned char *pDescription,
                                      unsigned char QueryType, ULONG *pRefId)
{
    struct full_ptr_xlat_tables_internal *internal = (struct full_ptr_xlat_tables_internal *)pXlatTables;
    ULONG Hash = 0;
    unsigned int i;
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

    /* simple hashing algorithm, don't know whether it matches native */
    for (i = 0; i < sizeof(pPointer); i++)
        Hash = (Hash * 3) ^ ((unsigned char *)&pPointer)[i];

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
    ULONG Hash = 0;
    unsigned int i;
    PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;

    TRACE("(%p, 0x%lx, %p, %p)\n", pXlatTables, RefId, pDescription, pPointer);

    if (!pXlatTables)
    {
        RpcRaiseException(ERROR_OUTOFMEMORY);
        return;
    }

    /* simple hashing algorithm, don't know whether it matches native */
    for (i = 0; i < sizeof(pPointer); i++)
        Hash = (Hash * 3) ^ ((unsigned char *)&pPointer)[i];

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
    ULONG Hash = 0;
    unsigned int i;
    PFULL_PTR_TO_REFID_ELEMENT XlatTableEntry;
    ULONG RefId = 0;

    TRACE("(%p, %p)\n", pXlatTables, Pointer);

    if (!Pointer)
        return 1;

    /* simple hashing algorithm, don't know whether it matches native */
    for (i = 0; i < sizeof(Pointer); i++)
        Hash = (Hash * 3) ^ ((unsigned char *)&Pointer)[i];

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
