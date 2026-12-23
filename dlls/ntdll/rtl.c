/*
 * NT basis DLL
 *
 * This file contains the Rtl* API functions. These should be implementable.
 *
 * Copyright 1996-1998 Marcus Meissner
 * Copyright 1999      Alex Korobka
 * Copyright 2003      Thomas Mertes
 * Crc32 code Copyright 1986 Gary S. Brown (Public domain)
 * Copyright 2025      Zhiyi Zhang for CodeWeavers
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

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winternl.h"
#include "ntuser.h"
#include "zlib.h"
#include "wine/debug.h"
#include "wine/exception.h"
#include "ntdll_misc.h"
#include "ddk/ntifs.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);
WINE_DECLARE_DEBUG_CHANNEL(debugstr);


static LONG WINAPI debug_exception_handler( EXCEPTION_POINTERS *eptr )
{
    EXCEPTION_RECORD *rec = eptr->ExceptionRecord;
    return (rec->ExceptionCode == DBG_PRINTEXCEPTION_C) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}

/******************************************************************************
 *	DbgPrint	[NTDLL.@]
 */
NTSTATUS WINAPIV DbgPrint(LPCSTR fmt, ...)
{
    NTSTATUS ret;
    va_list args;

    va_start(args, fmt);
    ret = vDbgPrintEx(0, DPFLTR_ERROR_LEVEL, fmt, args);
    va_end(args);
    return ret;
}


/******************************************************************************
 *	DbgPrintEx	[NTDLL.@]
 */
NTSTATUS WINAPIV DbgPrintEx(ULONG iComponentId, ULONG Level, LPCSTR fmt, ...)
{
    NTSTATUS ret;
    va_list args;

    va_start(args, fmt);
    ret = vDbgPrintEx(iComponentId, Level, fmt, args);
    va_end(args);
    return ret;
}

/******************************************************************************
 *	vDbgPrintEx	[NTDLL.@]
 */
NTSTATUS WINAPI vDbgPrintEx( ULONG id, ULONG level, LPCSTR fmt, va_list args )
{
    return vDbgPrintExWithPrefix( "", id, level, fmt, args );
}

/******************************************************************************
 *	vDbgPrintExWithPrefix  [NTDLL.@]
 */
NTSTATUS WINAPI vDbgPrintExWithPrefix( LPCSTR prefix, ULONG id, ULONG level, LPCSTR fmt, va_list args )
{
    ULONG level_mask = level <= 31 ? (1 << level) : level;
    SIZE_T len = strlen( prefix );
    char buf[1024], *end;

    strcpy( buf, prefix );
    len += _vsnprintf( buf + len, sizeof(buf) - len, fmt, args );
    end = buf + len - 1;

    WARN_(debugstr)(*end == '\n' ? "%08lx:%08lx: %s" : "%08lx:%08lx: %s\n", id, level_mask, buf);

    if (level_mask & (1 << DPFLTR_ERROR_LEVEL) && NtCurrentTeb()->Peb->BeingDebugged)
    {
        __TRY
        {
            EXCEPTION_RECORD record;
            record.ExceptionCode    = DBG_PRINTEXCEPTION_C;
            record.ExceptionFlags   = 0;
            record.ExceptionRecord  = NULL;
            record.ExceptionAddress = RtlRaiseException;
            record.NumberParameters = 2;
            record.ExceptionInformation[1] = (ULONG_PTR)buf;
            record.ExceptionInformation[0] = strlen( buf ) + 1;
            RtlRaiseException( &record );
        }
        __EXCEPT(debug_exception_handler)
        {
        }
        __ENDTRY
    }

    return STATUS_SUCCESS;
}


static struct ntuser_client_procs_table user_procs;

#define DEFINE_USER_FUNC(name,ptr) \
    LRESULT WINAPI name( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp ) { return (ptr)( hwnd, msg, wp, lp ); }

#define USER_FUNC(name,proc) \
    DEFINE_USER_FUNC( Ntdll##name##_A, user_procs.A[proc][0] ) \
    DEFINE_USER_FUNC( Ntdll##name##_W, user_procs.W[proc][0] )
ALL_NTUSER_CLIENT_PROCS
#undef USER_FUNC

static const struct ntuser_client_procs_table user_funcs =
{
#define USER_FUNC(name,proc) .A[proc] = { Ntdll##name##_A }, .W[proc] = { Ntdll##name##_W },
    ALL_NTUSER_CLIENT_PROCS
#undef USER_FUNC
};

static BOOL user_procs_init_done;

/***********************************************************************
 *	     RtlInitializeNtUserPfn   (NTDLL.@)
 */
NTSTATUS WINAPI RtlInitializeNtUserPfn( const void *client_procsA, ULONG procsA_size,
                                        const void *client_procsW, ULONG procsW_size,
                                        const void *client_workers, ULONG workers_size )
{
    if (procsA_size % sizeof(ntuser_client_func_ptr) || procsA_size > sizeof(user_procs.A) ||
        procsW_size % sizeof(ntuser_client_func_ptr) || procsW_size > sizeof(user_procs.W) ||
        workers_size % sizeof(ntuser_client_func_ptr) || workers_size > sizeof(user_procs.workers))
        return STATUS_INVALID_PARAMETER;

    if (user_procs_init_done) return STATUS_INVALID_PARAMETER;
    memcpy( user_procs.A, client_procsA, procsA_size );
    memcpy( user_procs.W, client_procsW, procsW_size );
    memcpy( user_procs.workers, client_workers, workers_size );
    user_procs_init_done = TRUE;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *	     RtlRetrieveNtUserPfn   (NTDLL.@)
 */
NTSTATUS WINAPI RtlRetrieveNtUserPfn( const void **client_procsA,
                                      const void **client_procsW,
                                      const void **client_workers )
{
    if (!user_procs_init_done) return STATUS_INVALID_PARAMETER;
    *client_procsA  = user_funcs.A;
    *client_procsW  = user_funcs.W;
    *client_workers = user_funcs.workers;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *	     RtlResetNtUserPfn   (NTDLL.@)
 */
NTSTATUS WINAPI RtlResetNtUserPfn(void)
{
    if (!user_procs_init_done) return STATUS_INVALID_PARAMETER;
    user_procs_init_done = FALSE;
    memset( &user_procs, 0, sizeof(user_procs) );
    return STATUS_SUCCESS;
}

/* data is a place holder to align stored data on a 8 byte boundary */
struct rtl_generic_table_entry
{
    RTL_SPLAY_LINKS splay_links;
    LIST_ENTRY list_entry;
    LONGLONG data;
};

static void *get_data_from_splay_links(RTL_SPLAY_LINKS *links)
{
    return (unsigned char *)links + FIELD_OFFSET(struct rtl_generic_table_entry, data);
}

static void *get_data_from_list_entry(LIST_ENTRY *list_entry)
{
    return (unsigned char *)list_entry + FIELD_OFFSET(struct rtl_generic_table_entry, data)
        - FIELD_OFFSET(struct rtl_generic_table_entry, list_entry);
}

static LIST_ENTRY *get_list_entry_from_splay_links(RTL_SPLAY_LINKS *links)
{
    return (LIST_ENTRY *)((unsigned char *)links + FIELD_OFFSET(struct rtl_generic_table_entry, list_entry));
}

static RTL_SPLAY_LINKS *rtl_splay_find(RTL_GENERIC_TABLE *table, void *value)
{
    RTL_GENERIC_COMPARE_RESULTS result;
    RTL_SPLAY_LINKS *child;

    child = table->TableRoot;
    while (child)
    {
        result = table->CompareRoutine(table, get_data_from_splay_links(child), value);
        if (result == GenericLessThan)
            child = child->RightChild;
        else if (result == GenericGreaterThan)
            child = child->LeftChild;
        else
            return child;
    }
    return NULL;
}

static void rtl_splay_replace(RTL_SPLAY_LINKS *x, RTL_SPLAY_LINKS *y, RTL_SPLAY_LINKS **root)
{
    if (RtlIsRoot(x))
        *root = y;
    else if (RtlIsLeftChild(x))
        x->Parent->LeftChild = y;
    else
        x->Parent->RightChild = y;

    if (y)
        y->Parent = RtlIsRoot(x) ? y : x->Parent;
}

static void rtl_splay_left_rotate(RTL_SPLAY_LINKS *x)
{
    RTL_SPLAY_LINKS *y = x->RightChild;

    if (y)
    {
        x->RightChild = y->LeftChild;
        if (y->LeftChild)
            y->LeftChild->Parent = x;

        y->Parent = RtlIsRoot(x) ? y : x->Parent;
    }

    if (!RtlIsRoot(x))
    {
        if (RtlIsLeftChild(x))
            x->Parent->LeftChild = y;
        else
            x->Parent->RightChild = y;
    }

    if (y)
        y->LeftChild = x;
    x->Parent = y;
}

static void rtl_splay_right_rotate(RTL_SPLAY_LINKS *x)
{
    RTL_SPLAY_LINKS *y = x->LeftChild;

    if (y)
    {
        x->LeftChild = y->RightChild;
        if (y->RightChild)
            y->RightChild->Parent = x;

        y->Parent = RtlIsRoot(x) ? y : x->Parent;
    }

    if (!RtlIsRoot(x))
    {
        if (RtlIsLeftChild(x))
            x->Parent->LeftChild = y;
        else
            x->Parent->RightChild = y;
    }

    if (y)
        y->RightChild = x;
    x->Parent = y;
}

/******************************************************************************
 *  RtlSubtreePredecessor           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlSubtreePredecessor(RTL_SPLAY_LINKS *links)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p)\n", links);

    child = RtlLeftChild(links);
    if (!child)
        return NULL;

    while (RtlRightChild(child))
        child = RtlRightChild(child);

    return child;
}

/******************************************************************************
 *  RtlSubtreeSuccessor           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlSubtreeSuccessor(RTL_SPLAY_LINKS *links)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p)\n", links);

    child = RtlRightChild(links);
    if (!child)
        return NULL;

    while (RtlLeftChild(child))
        child = RtlLeftChild(child);

    return child;
}

/******************************************************************************
 *  RtlRealPredecessor           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlRealPredecessor(RTL_SPLAY_LINKS *links)
{
    PRTL_SPLAY_LINKS child;

    TRACE("(%p)\n", links);

    child = RtlLeftChild(links);
    if (child)
    {
        while (RtlRightChild(child))
            child = RtlRightChild(child);
        return child;
    }

    child = links;
    while (RtlIsLeftChild(child))
        child = RtlParent(child);

    if (RtlIsRightChild(child))
        return RtlParent(child);

    return NULL;
}

/******************************************************************************
 *  RtlRealSuccessor           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlRealSuccessor(RTL_SPLAY_LINKS *links)
{
    PRTL_SPLAY_LINKS child;

    TRACE("(%p)\n", links);

    child = RtlRightChild(links);
    if (child)
    {
        while (RtlLeftChild(child))
            child = RtlLeftChild(child);
        return child;
    }

    child = links;
    while (RtlIsRightChild(child))
        child = RtlParent(child);

    if (RtlIsLeftChild(child))
        return RtlParent(child);

    return NULL;
}

/******************************************************************************
 *  RtlSplay           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlSplay(RTL_SPLAY_LINKS *links)
{
    TRACE("(%p)\n", links);

    while (!RtlIsRoot(links))
    {
        if (RtlIsRoot(links->Parent))
        {
            /* Zig */
            if (RtlIsLeftChild(links))
                rtl_splay_right_rotate(links->Parent);
            /* Zag */
            else
                rtl_splay_left_rotate(links->Parent);
        }
        /* Zig-Zig */
        else if (RtlIsLeftChild(links->Parent) && RtlIsLeftChild(links))
        {
            rtl_splay_right_rotate(links->Parent->Parent);
            rtl_splay_right_rotate(links->Parent);
        }
        /* Zag-Zag */
        else if (RtlIsRightChild(links->Parent) && RtlIsRightChild(links))
        {
            rtl_splay_left_rotate(links->Parent->Parent);
            rtl_splay_left_rotate(links->Parent);
        }
        /* Zig-Zag */
        else if (RtlIsRightChild(links->Parent) && RtlIsLeftChild(links))
        {
            rtl_splay_right_rotate(links->Parent);
            rtl_splay_left_rotate(links->Parent);
        }
        /* Zag-Zig */
        else
        {
            rtl_splay_left_rotate(links->Parent);
            rtl_splay_right_rotate(links->Parent);
        }
    }

    return links;
}

/******************************************************************************
 *  RtlDeleteNoSplay           [NTDLL.@]
 */
void WINAPI RtlDeleteNoSplay(RTL_SPLAY_LINKS *links, RTL_SPLAY_LINKS **root)
{
    TRACE("(%p, %p)\n", links, root);

    if (RtlIsRoot(links) && !RtlLeftChild(links) && !RtlRightChild(links))
    {
        *root = NULL;
    }
    else  if (!links->LeftChild)
    {
        rtl_splay_replace(links, links->RightChild, root);
    }
    else if (!links->RightChild)
    {
        rtl_splay_replace(links, links->LeftChild, root);
    }
    else
    {
        RTL_SPLAY_LINKS *predecessor = RtlSubtreePredecessor(links);
        if (predecessor->Parent != links)
        {
            rtl_splay_replace(predecessor, predecessor->LeftChild, root);
            RtlInsertAsLeftChild(predecessor, links->LeftChild);
        }
        rtl_splay_replace(links, predecessor, root);
        RtlInsertAsRightChild(predecessor, links->RightChild);
    }
}

/******************************************************************************
 *  RtlDelete           [NTDLL.@]
 */
RTL_SPLAY_LINKS * WINAPI RtlDelete(RTL_SPLAY_LINKS *links)
{
    RTL_SPLAY_LINKS *root, *to_splay;

    TRACE("(%p)\n", links);

    if (RtlIsRoot(links) && !RtlLeftChild(links) && !RtlRightChild(links))
    {
        return NULL;
    }
    else if (!links->LeftChild)
    {
        rtl_splay_replace(links, links->RightChild, &root);
        if (RtlIsRoot(links))
            return links->RightChild;

        to_splay = links->Parent;
    }
    else if (!links->RightChild)
    {
        rtl_splay_replace(links, links->LeftChild, &root);
        if (RtlIsRoot(links))
            return links->LeftChild;

        to_splay = links->Parent;
    }
    else
    {
        RTL_SPLAY_LINKS *predecessor = RtlSubtreePredecessor(links);
        if (predecessor->Parent != links)
        {
            rtl_splay_replace(predecessor, predecessor->LeftChild, &root);
            RtlInsertAsLeftChild(predecessor, links->LeftChild);
            /* Delete operation first swap the value of node to delete and that of the predecessor
             * and then delete the predecessor instead. Finally, the parent of the actual deleted
             * node, which is the predecessor, is splayed afterwards */
            to_splay = predecessor->Parent;
        }
        else
        {
            /* links is the parent of predecessor. So after swapping, the parent of links is in
             * fact the predecessor. So predecessor gets splayed */
            to_splay = predecessor;
        }
        rtl_splay_replace(links, predecessor, &root);
        RtlInsertAsRightChild(predecessor, links->RightChild);
    }

    return RtlSplay(to_splay);
}

/******************************************************************************
 *  RtlInitializeGenericTable           [NTDLL.@]
 */
void WINAPI RtlInitializeGenericTable(RTL_GENERIC_TABLE *table, PRTL_GENERIC_COMPARE_ROUTINE compare,
                                      PRTL_GENERIC_ALLOCATE_ROUTINE allocate, PRTL_GENERIC_FREE_ROUTINE free,
                                      void *context)
{
    TRACE("(%p, %p, %p, %p, %p)\n", table, compare, allocate, free, context);

    table->TableRoot = NULL;
    table->InsertOrderList.Flink = &table->InsertOrderList;
    table->InsertOrderList.Blink = &table->InsertOrderList;
    table->OrderedPointer = &table->InsertOrderList;
    table->NumberGenericTableElements = 0;
    table->WhichOrderedElement = 0;
    table->CompareRoutine = compare;
    table->AllocateRoutine = allocate;
    table->FreeRoutine = free;
    table->TableContext = context;
}

/******************************************************************************
 *  RtlIsGenericTableEmpty           [NTDLL.@]
 */
BOOLEAN WINAPI RtlIsGenericTableEmpty(RTL_GENERIC_TABLE *table)
{
    TRACE("(%p)\n", table);
    return !table->TableRoot;
}

/***********************************************************************
 *           RtlInsertElementGenericTable  (NTDLL.@)
 */
void * WINAPI RtlInsertElementGenericTable(RTL_GENERIC_TABLE *table, void *value, CLONG size, BOOLEAN *new_element)
{
    RTL_SPLAY_LINKS *child, *parent = NULL;
    RTL_GENERIC_COMPARE_RESULTS result;
    void *buffer;

    TRACE("(%p, %p, %lu, %p)\n", table, value, size, new_element);

    child = table->TableRoot;
    while (child)
    {
        buffer = get_data_from_splay_links(child);
        result = table->CompareRoutine(table, buffer, value);
        parent = child;
        if (result == GenericLessThan)
        {
            child = child->RightChild;
        }
        else if (result == GenericGreaterThan)
        {
            child = child->LeftChild;
        }
        else
        {
            if (new_element)
                *new_element = FALSE;
            return buffer;
        }
    }

    /* data should be stored on a 8 byte boundary */
    child = (RTL_SPLAY_LINKS *)table->AllocateRoutine(table, size + FIELD_OFFSET(struct rtl_generic_table_entry, data));
    RtlInitializeSplayLinks(child);
    InsertTailList(&table->InsertOrderList, get_list_entry_from_splay_links(child));
    buffer = get_data_from_splay_links(child);
    memcpy(buffer, value, size);

    if (parent)
    {
        buffer = get_data_from_splay_links(parent);
        result = table->CompareRoutine(table, buffer, value);
        if (result == GenericLessThan)
            RtlInsertAsRightChild(parent, child);
        else
            RtlInsertAsLeftChild(parent, child);
    }

    if (new_element)
        *new_element = TRUE;
    table->TableRoot = RtlSplay(child);
    table->NumberGenericTableElements++;
    return get_data_from_splay_links(child);
}

BOOLEAN WINAPI RtlDeleteElementGenericTable(RTL_GENERIC_TABLE *table, void *value)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p, %p)\n", table, value);

    child = rtl_splay_find(table, value);
    if (!child)
        return FALSE;

    table->TableRoot = RtlDelete(child);
    RemoveEntryList(get_list_entry_from_splay_links(child));
    table->NumberGenericTableElements--;
    table->OrderedPointer = &table->InsertOrderList;
    table->WhichOrderedElement = 0;
    table->FreeRoutine(table, child);
    return TRUE;
}

/******************************************************************************
 *  RtlEnumerateGenericTableWithoutSplaying           [NTDLL.@]
 */
void * WINAPI RtlEnumerateGenericTableWithoutSplaying(RTL_GENERIC_TABLE *table, PVOID *previous)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p, %p)\n", table, previous);

    if (RtlIsGenericTableEmpty(table))
        return NULL;

    if (!*previous)
    {
        /* Find the smallest element */
        child = table->TableRoot;
        while (RtlLeftChild(child))
            child = RtlLeftChild(child);
    }
    else
    {
        /* Find the successor of the previous element */
        child = RtlRealSuccessor(*previous);
        if (!child)
            return NULL;
    }

    *previous = child;
    return get_data_from_splay_links(child);
}

/******************************************************************************
 *  RtlEnumerateGenericTable           [NTDLL.@]
 *
 * RtlEnumerateGenericTable() uses TableRoot to keep track of enumeration status according to tests.
 * This also means that other functions that change TableRoot should not be used during enumerations.
 * Otherwise, RtlEnumerateGenericTable() won't be able to find the correct next element when restart
 * is FALSE. This is also the case on Windows.
 */
void * WINAPI RtlEnumerateGenericTable(RTL_GENERIC_TABLE *table, BOOLEAN restart)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p, %d)\n", table, restart);

    if (RtlIsGenericTableEmpty(table))
        return NULL;

    if (restart)
    {
        /* Find the smallest element */
        child = table->TableRoot;
        while (RtlLeftChild(child))
            child = RtlLeftChild(child);
    }
    else
    {
        /* Find the successor of the root */
        child = RtlRealSuccessor(table->TableRoot);
        if (!child)
            return NULL;
    }

    table->TableRoot = RtlSplay(child);
    return get_data_from_splay_links(child);
}

/******************************************************************************
 *  RtlNumberGenericTableElements           [NTDLL.@]
 */
ULONG WINAPI RtlNumberGenericTableElements(RTL_GENERIC_TABLE *table)
{
    TRACE("(%p)\n", table);
    return table->NumberGenericTableElements;
}

/******************************************************************************
 *  RtlGetElementGenericTable           [NTDLL.@]
 */
void * WINAPI RtlGetElementGenericTable(RTL_GENERIC_TABLE *table, ULONG index)
{
    ULONG count, ordered_element_index;
    LIST_ENTRY *list_entry;
    BOOL forward;

    TRACE("(%p, %lu)\n", table, index);

    if (index >= table->NumberGenericTableElements)
        return NULL;

    /* No OrderedPointer, use list header InsertOrderList */
    if (table->WhichOrderedElement == 0)
    {
        /*
         * |  lower half  | upper half |
         * ^       ^      ^            ^
         * head, 0 |      |            tail, table->NumberGenericTableElements - 1
         *         |      (table->NumberGenericTableElements - 1) / 2
         *         index closer to head
         */
        if (index <= (table->NumberGenericTableElements - 1) / 2)
        {
            list_entry = table->InsertOrderList.Flink;
            count = index;
            forward = TRUE;
        }
        /*
         * |  lower half  | upper half |
         * ^              ^       ^    ^
         * head, 0        |       |    tail, table->NumberGenericTableElements - 1
         *                |       index closer to tail
         *                (table->NumberGenericTableElements - 1) / 2
         */
        else
        {
            list_entry = table->InsertOrderList.Blink;
            count = table->NumberGenericTableElements - index - 1;
            forward = FALSE;
        }
    }
    /* Has OrderedPointer, decide to use list header or OrderedPointer */
    else
    {
        ordered_element_index = table->WhichOrderedElement - 1;

        /*
         * | -------------- | ---------- |
         * ^         ^      ^            ^
         * head, 0   |      |            table->NumberGenericTableElements - 1
         *           |      ordered_element_index
         *           index, 0 <= index <= ordered_element_index
         */
        if (index <= ordered_element_index)
        {
            /*
             * | ------------------- |
             * ^          ^          ^
             * | <--d1--> | <--d2--> |
             * head, 0    |          ordered_element_index
             *            index
             *
             */
            /* d1 <= d2, index is closer to head, forward from head */
            if (index <= ordered_element_index - index)
            {
                list_entry = table->InsertOrderList.Flink;
                count = index;
                forward = TRUE;
            }
            /* d1 > d2, index is closer to ordered_element_index, backward from ordered_element_index */
            else
            {
                list_entry = table->OrderedPointer;
                count = ordered_element_index - index;
                forward = FALSE;
            }
        }
        /*
         * | ------ | ---------- |
         * ^        ^  ^         ^
         * head, 0  |  |         tail, table->NumberGenericTableElements - 1
         *          |  index, ordered_element_index < index <= table->NumberGenericTableElements - 1
         *          ordered_element_index
         */
        else
        {
            /*
             * | --------------------------------|
             * ^                      ^          ^
             * | <--------d1--------> | <--d2--> |
             * ordered_element_index  |          tail, table->NumberGenericTableElements - 1
             *                        index
             *
             */
            /* d1 <= d2, index is closer to ordered_element_index, forward from ordered_element_index */
            if (index - ordered_element_index <= table->NumberGenericTableElements - index - 1)
            {
                list_entry = table->OrderedPointer;
                count = index - ordered_element_index;
                forward = TRUE;
            }
            /* d1 > d2, index is closer to tail, backward from tail */
            else
            {
                list_entry = table->InsertOrderList.Blink;
                count = table->NumberGenericTableElements - index - 1;
                forward = FALSE;
            }
        }
    }

    if (forward)
    {
        while (count--)
            list_entry = list_entry->Flink;
    }
    else
    {
        while (count--)
            list_entry = list_entry->Blink;
    }

    table->OrderedPointer = list_entry;
    table->WhichOrderedElement = index + 1;
    return get_data_from_list_entry(list_entry);
}

/******************************************************************************
 *  RtlLookupElementGenericTable           [NTDLL.@]
 */
void * WINAPI RtlLookupElementGenericTable(RTL_GENERIC_TABLE *table, void *value)
{
    RTL_SPLAY_LINKS *child;

    TRACE("(%p, %p)\n", table, value);

    child = rtl_splay_find(table, value);
    if (!child)
        return FALSE;

    table->TableRoot = RtlSplay(child);
    return get_data_from_splay_links(child);
}

/******************************************************************************
 *  RtlAssert                           [NTDLL.@]
 *
 * Fail a debug assertion.
 *
 * RETURNS
 *  Nothing. This call does not return control to its caller.
 *
 * NOTES
 * Not implemented in non-debug versions.
 */
void WINAPI RtlAssert(void *assertion, void *filename, ULONG linenumber, char *message)
{
    FIXME("(%s, %s, %lu, %s): stub\n", debugstr_a((char*)assertion), debugstr_a((char*)filename),
        linenumber, debugstr_a(message));
}

/*********************************************************************
 *                  RtlComputeCrc32   [NTDLL.@]
 *
 * Calculate the CRC32 checksum of a block of bytes
 *
 * PARAMS
 *  dwInitial [I] Initial CRC value
 *  pData     [I] Data block
 *  iLen      [I] Length of the byte block
 *
 * RETURNS
 *  The cumulative CRC32 of dwInitial and iLen bytes of the pData block.
 */
DWORD WINAPI RtlComputeCrc32(DWORD dwInitial, const BYTE *pData, INT iLen)
{
    return crc32( dwInitial, pData, iLen );
}


/*************************************************************************
 * RtlUlonglongByteSwap    [NTDLL.@]
 *
 * Swap the bytes of an unsigned long long value.
 *
 * PARAMS
 *  i [I] Value to swap bytes of
 *
 * RETURNS
 *  The value with its bytes swapped.
 */
#ifdef __i386__
__ASM_FASTCALL_FUNC(RtlUlonglongByteSwap, 8,
                    "movl 4(%esp),%edx\n\t"
                    "bswap %edx\n\t"
                    "movl 8(%esp),%eax\n\t"
                    "bswap %eax\n\t"
                    "ret $8")
#endif

/*************************************************************************
 * RtlUlongByteSwap    [NTDLL.@]
 *
 * Swap the bytes of an unsigned int value.
 *
 * NOTES
 *  ix86 version takes argument in %ecx. Other systems use the inline version.
 */
#ifdef __i386__
__ASM_FASTCALL_FUNC(RtlUlongByteSwap, 4,
                    "movl %ecx,%eax\n\t"
                    "bswap %eax\n\t"
                    "ret")
#endif

/*************************************************************************
 * RtlUshortByteSwap    [NTDLL.@]
 *
 * Swap the bytes of an unsigned short value.
 *
 * NOTES
 *  i386 version takes argument in %cx. Other systems use the inline version.
 */
#ifdef __i386__
__ASM_FASTCALL_FUNC(RtlUshortByteSwap, 4,
                    "movb %ch,%al\n\t"
                    "movb %cl,%ah\n\t"
                    "ret")
#endif


/*************************************************************************
 * RtlUniform   [NTDLL.@]
 *
 * Generates a uniform random number
 *
 * PARAMS
 *  seed [O] The seed of the Random function
 *
 * RETURNS
 *  It returns a random number uniformly distributed over [0..MAXLONG-1].
 *
 * NOTES
 *  Generates a uniform random number using a linear congruential generator.
 *
 * DIFFERENCES
 *  The native documentation states that the random number is
 *  uniformly distributed over [0..MAXLONG]. In reality the native
 *  function and our function return a random number uniformly
 *  distributed over [0..MAXLONG-1].
 */
ULONG WINAPI RtlUniform( ULONG *seed )
{
    /* See the tests for details. */
    return (*seed = ((ULONGLONG)*seed * 0x7fffffed + 0x7fffffc3) % 0x7fffffff);
}


/*************************************************************************
 * RtlRandom   [NTDLL.@]
 *
 * Generates a random number
 *
 * PARAMS
 *  seed [O] The seed of the Random function
 *
 * RETURNS
 *  It returns a random number distributed over [0..MAXLONG-1].
 */
ULONG WINAPI RtlRandom (PULONG seed)
{
    static ULONG saved_value[128] =
    { /*   0 */ 0x4c8bc0aa, 0x4c022957, 0x2232827a, 0x2f1e7626, 0x7f8bdafb, 0x5c37d02a, 0x0ab48f72, 0x2f0c4ffa,
      /*   8 */ 0x290e1954, 0x6b635f23, 0x5d3885c0, 0x74b49ff8, 0x5155fa54, 0x6214ad3f, 0x111e9c29, 0x242a3a09,
      /*  16 */ 0x75932ae1, 0x40ac432e, 0x54f7ba7a, 0x585ccbd5, 0x6df5c727, 0x0374dad1, 0x7112b3f1, 0x735fc311,
      /*  24 */ 0x404331a9, 0x74d97781, 0x64495118, 0x323e04be, 0x5974b425, 0x4862e393, 0x62389c1d, 0x28a68b82,
      /*  32 */ 0x0f95da37, 0x7a50bbc6, 0x09b0091c, 0x22cdb7b4, 0x4faaed26, 0x66417ccd, 0x189e4bfa, 0x1ce4e8dd,
      /*  40 */ 0x5274c742, 0x3bdcf4dc, 0x2d94e907, 0x32eac016, 0x26d33ca3, 0x60415a8a, 0x31f57880, 0x68c8aa52,
      /*  48 */ 0x23eb16da, 0x6204f4a1, 0x373927c1, 0x0d24eb7c, 0x06dd7379, 0x2b3be507, 0x0f9c55b1, 0x2c7925eb,
      /*  56 */ 0x36d67c9a, 0x42f831d9, 0x5e3961cb, 0x65d637a8, 0x24bb3820, 0x4d08e33d, 0x2188754f, 0x147e409e,
      /*  64 */ 0x6a9620a0, 0x62e26657, 0x7bd8ce81, 0x11da0abb, 0x5f9e7b50, 0x23e444b6, 0x25920c78, 0x5fc894f0,
      /*  72 */ 0x5e338cbb, 0x404237fd, 0x1d60f80f, 0x320a1743, 0x76013d2b, 0x070294ee, 0x695e243b, 0x56b177fd,
      /*  80 */ 0x752492e1, 0x6decd52f, 0x125f5219, 0x139d2e78, 0x1898d11e, 0x2f7ee785, 0x4db405d8, 0x1a028a35,
      /*  88 */ 0x63f6f323, 0x1f6d0078, 0x307cfd67, 0x3f32a78a, 0x6980796c, 0x462b3d83, 0x34b639f2, 0x53fce379,
      /*  96 */ 0x74ba50f4, 0x1abc2c4b, 0x5eeaeb8d, 0x335a7a0d, 0x3973dd20, 0x0462d66b, 0x159813ff, 0x1e4643fd,
      /* 104 */ 0x06bc5c62, 0x3115e3fc, 0x09101613, 0x47af2515, 0x4f11ec54, 0x78b99911, 0x3db8dd44, 0x1ec10b9b,
      /* 112 */ 0x5b5506ca, 0x773ce092, 0x567be81a, 0x5475b975, 0x7a2cde1a, 0x494536f5, 0x34737bb4, 0x76d9750b,
      /* 120 */ 0x2a1f6232, 0x2e49644d, 0x7dddcbe7, 0x500cebdb, 0x619dab9e, 0x48c626fe, 0x1cda3193, 0x52dabe9d };
    ULONG rand;
    int pos;
    ULONG result;

    rand = (*seed * 0x7fffffed + 0x7fffffc3) % 0x7fffffff;
    *seed = (rand * 0x7fffffed + 0x7fffffc3) % 0x7fffffff;
    pos = *seed & 0x7f;
    result = saved_value[pos];
    saved_value[pos] = rand;
    return(result);
}


/*************************************************************************
 * RtlRandomEx   [NTDLL.@]
 */
ULONG WINAPI RtlRandomEx( ULONG *seed )
{
    WARN( "semi-stub: should use a different algorithm\n" );
    return RtlRandom( seed );
}

/***********************************************************************
 * get_process_cookie (internal)
 */
static ULONG get_process_cookie(void)
{
    static ULONG process_cookie;

    if (!process_cookie)
    {
        ULONG cookie;

        NtQueryInformationProcess( GetCurrentProcess(), ProcessCookie, &cookie, sizeof(cookie), NULL );
        InterlockedCompareExchange( (LONG volatile *)&process_cookie, cookie, 0 );
    }
    return process_cookie;
}

#define BIT_COUNT_IN_POINTER (sizeof(void *) * 8)

/*************************************************************************
 * RtlEncodePointer   [NTDLL.@]
 */
PVOID WINAPI RtlEncodePointer( PVOID ptr )
{
    ULONG cookie = get_process_cookie();
    ULONG rotate = cookie % BIT_COUNT_IN_POINTER;
    ULONG_PTR ptrval = (ULONG_PTR)ptr ^ cookie;

    return (void *)((ptrval >> rotate) | (ptrval << ((BIT_COUNT_IN_POINTER - rotate) % BIT_COUNT_IN_POINTER)));
}

/*************************************************************************
 * RtlDecodePointer   [NTDLL.@]
 */
PVOID WINAPI RtlDecodePointer( PVOID ptr )
{
    ULONG cookie = get_process_cookie();
    ULONG rotate = cookie % BIT_COUNT_IN_POINTER;
    ULONG_PTR ptrval = (ULONG_PTR)ptr;

    ptrval = (ptrval << rotate) | (ptrval >> ((BIT_COUNT_IN_POINTER - rotate) % BIT_COUNT_IN_POINTER));
    return (void *)(ptrval ^ cookie);
}

/******************************************************************************
 *  RtlGetCompressionWorkSpaceSize		[NTDLL.@]
 */
NTSTATUS WINAPI RtlGetCompressionWorkSpaceSize(USHORT format, PULONG compress_workspace,
                                               PULONG decompress_workspace)
{
    TRACE("0x%04x, %p, %p\n", format, compress_workspace, decompress_workspace);

    switch (format & COMPRESSION_FORMAT_MASK)
    {
        case COMPRESSION_FORMAT_LZNT1:
            if (compress_workspace)
                *compress_workspace = 0x8000;
            if (decompress_workspace)
                *decompress_workspace = 0x1000;
            return STATUS_SUCCESS;

        case COMPRESSION_FORMAT_NONE:
        case COMPRESSION_FORMAT_DEFAULT:
            return STATUS_INVALID_PARAMETER;

        default:
            FIXME("format %u not implemented\n", format);
            return STATUS_UNSUPPORTED_COMPRESSION;
    }
}

static inline ULONG lznt1_hash3(const UCHAR *p)
{
    return (((ULONG)p[0] << 4) ^ ((ULONG)p[1] << 2) ^ p[2]) & 0x3ff;
}

struct lznt1_workspace
{
    USHORT head[1024];
    USHORT prev[0x1000];
    UCHAR comp_buf[0x1000];
};

C_ASSERT(sizeof(struct lznt1_workspace) + sizeof(USHORT) <= 0x8000);

/* compress a single LZNT1 chunk (<= 0x1000 bytes); returns compressed payload size,
 * or >= block_size if the chunk is incompressible */
static ULONG lznt1_compress_chunk(const UCHAR *src, ULONG block_size, struct lznt1_workspace *ws)
{
    USHORT *head = ws->head, *prev = ws->prev;
    UCHAR *dst = ws->comp_buf;
    ULONG p = 0, out = 0;

    memset(ws->head, 0xff, sizeof(ws->head));

    while (p < block_size)
    {
        ULONG flag_idx = out++;
        UCHAR flags = 0;
        ULONG bit;

        if (out >= block_size) return block_size;

        for (bit = 0; bit < 8 && p < block_size; bit++)
        {
            ULONG disp_bits, len_bits, max_disp, max_len;
            ULONG best_len = 0, best_disp = 0;

            if (p > 0 && p + 3 <= block_size)
            {
                ULONG min_pos, h, steps = 0;
                USHORT cand;

                for (disp_bits = 12; disp_bits > 4; disp_bits--)
                    if ((1u << (disp_bits - 1)) < p) break;
                len_bits = 16 - disp_bits;
                max_disp = 1u << disp_bits;
                max_len = min(block_size - p, (1u << len_bits) + 2);
                min_pos = p > max_disp ? p - max_disp : 0;

                h = lznt1_hash3(src + p);
                cand = head[h];
                while (cand != 0xffff && cand >= min_pos && steps++ < 128)
                {
                    if (src[cand] == src[p] && src[cand + 1] == src[p + 1] && src[cand + 2] == src[p + 2])
                    {
                        ULONG len = 3;
                        while (len < max_len && src[cand + len] == src[p + len]) len++;
                        if (len > best_len)
                        {
                            best_len = len;
                            best_disp = p - cand;
                            if (best_len == max_len) break;
                        }
                    }
                    cand = prev[cand];
                }
            }

            if (best_len >= 3)
            {
                WORD code;
                ULONG k;

                if (out + 2 >= block_size) return block_size;

                for (disp_bits = 12; disp_bits > 4; disp_bits--)
                    if ((1u << (disp_bits - 1)) < p) break;
                len_bits = 16 - disp_bits;

                code = (WORD)(((best_disp - 1) << len_bits) | (best_len - 3));
                flags |= (UCHAR)(1u << bit);
                dst[out++] = (UCHAR)(code & 0xff);
                dst[out++] = (UCHAR)(code >> 8);

                for (k = 0; k < best_len; k++)
                {
                    if (p + k + 3 <= block_size)
                    {
                        ULONG h = lznt1_hash3(src + p + k);
                        prev[p + k] = head[h];
                        head[h] = (USHORT)(p + k);
                    }
                }
                p += best_len;
            }
            else
            {
                if (out + 1 >= block_size) return block_size;
                dst[out++] = src[p];
                if (p + 3 <= block_size)
                {
                    ULONG h = lznt1_hash3(src + p);
                    prev[p] = head[h];
                    head[h] = (USHORT)p;
                }
                p++;
            }
        }
        dst[flag_idx] = flags;
    }

    return out;
}

/* compress data using LZNT1 */
static NTSTATUS lznt1_compress(UCHAR *src, ULONG src_size, UCHAR *dst, ULONG dst_size,
                               ULONG chunk_size, ULONG *final_size, UCHAR *workspace)
{
    UCHAR *src_cur = src, *dst_cur = dst;
    ULONG src_rem = src_size, dst_rem = dst_size;
    struct lznt1_workspace *ws, *alloc_ws = NULL;
    ULONG block_size, comp_len;
    NTSTATUS status = STATUS_SUCCESS;

    if (workspace)
        ws = (struct lznt1_workspace *)(((UINT_PTR)workspace + sizeof(USHORT) - 1) & ~(sizeof(USHORT) - 1));
    else if (!(ws = alloc_ws = RtlAllocateHeap(GetProcessHeap(), 0, sizeof(*ws))))
        return STATUS_NO_MEMORY;

    while (src_rem)
    {
        /* determine size of current chunk */
        block_size = min(0x1000u, src_rem);
        comp_len = lznt1_compress_chunk(src_cur, block_size, ws);

        if (comp_len < block_size)
        {
            if (dst_rem < sizeof(WORD) + comp_len)
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            *(WORD *)dst_cur = (WORD)(0xb000 | (comp_len - 1));
            dst_cur += sizeof(WORD);
            memcpy(dst_cur, ws->comp_buf, comp_len);
            dst_cur += comp_len;
            dst_rem -= sizeof(WORD) + comp_len;
        }
        else
        {
            if (dst_rem < sizeof(WORD) + block_size)
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            *(WORD *)dst_cur = (WORD)(0x3000 | (block_size - 1));
            dst_cur += sizeof(WORD);
            memcpy(dst_cur, src_cur, block_size);
            dst_cur += block_size;
            dst_rem -= sizeof(WORD) + block_size;
        }

        src_cur += block_size;
        src_rem -= block_size;
    }

    if (alloc_ws) RtlFreeHeap(GetProcessHeap(), 0, alloc_ws);

    if (status == STATUS_SUCCESS && final_size)
        *final_size = dst_size - dst_rem;

    return status;
}

/******************************************************************************
 *  RtlCompressBuffer		[NTDLL.@]
 */
NTSTATUS WINAPI RtlCompressBuffer(USHORT format, PUCHAR uncompressed, ULONG uncompressed_size,
                                  PUCHAR compressed, ULONG compressed_size, ULONG chunk_size,
                                  PULONG final_size, PVOID workspace)
{
    TRACE("0x%04x, %p, %lu, %p, %lu, %lu, %p, %p\n", format, uncompressed,
          uncompressed_size, compressed, compressed_size, chunk_size, final_size, workspace);

    switch (format & COMPRESSION_FORMAT_MASK)
    {
        case COMPRESSION_FORMAT_LZNT1:
            return lznt1_compress(uncompressed, uncompressed_size, compressed,
                                  compressed_size, chunk_size, final_size, workspace);

        case COMPRESSION_FORMAT_NONE:
        case COMPRESSION_FORMAT_DEFAULT:
            return STATUS_INVALID_PARAMETER;

        default:
            FIXME("format %u not implemented\n", format);
            return STATUS_UNSUPPORTED_COMPRESSION;
    }
}

/* decompress a single LZNT1 chunk */
static UCHAR *lznt1_decompress_chunk(UCHAR *dst, ULONG dst_size, UCHAR *src, ULONG src_size)
{
    UCHAR *src_cur = src, *src_end = src + src_size;
    UCHAR *dst_cur = dst, *dst_end = dst + dst_size;
    ULONG displacement_bits, length_bits;
    ULONG code_displacement, code_length;
    WORD flags, code;

    while (src_cur < src_end && dst_cur < dst_end)
    {
        flags = 0x8000 | *src_cur++;
        while ((flags & 0xff00) && src_cur < src_end)
        {
            if (flags & 1)
            {
                /* backwards reference */
                if (src_cur + sizeof(WORD) > src_end)
                    return NULL;

                code = *(WORD *)src_cur;
                src_cur += sizeof(WORD);

                /* find length / displacement bits */
                for (displacement_bits = 12; displacement_bits > 4; displacement_bits--)
                    if ((1 << (displacement_bits - 1)) < dst_cur - dst) break;

                length_bits       = 16 - displacement_bits;
                code_length       = (code & ((1 << length_bits) - 1)) + 3;
                code_displacement = (code >> length_bits) + 1;

                if (dst_cur < dst + code_displacement)
                    return NULL;

                /* copy bytes of chunk - we can't use memcpy() since source and dest can
                 * be overlapping, and the same bytes can be repeated over and over again */
                while (code_length--)
                {
                    if (dst_cur >= dst_end) return dst_cur;
                    *dst_cur = *(dst_cur - code_displacement);
                    dst_cur++;
                }
            }
            else
            {
                /* uncompressed data */
                if (dst_cur >= dst_end) return dst_cur;
                *dst_cur++ = *src_cur++;
            }
            flags >>= 1;
        }
    }

    return dst_cur;
}

/* decompress data encoded with LZNT1 */
static NTSTATUS lznt1_decompress(UCHAR *dst, ULONG dst_size, UCHAR *src, ULONG src_size,
                                 ULONG offset, ULONG *final_size, UCHAR *workspace, BOOL is_fragment)
{
    UCHAR *src_cur = src, *src_end = src + src_size;
    UCHAR *dst_cur = dst, *dst_end = dst + dst_size;
    ULONG chunk_size, block_size;
    WORD chunk_header;
    UCHAR *ptr;

    if (src_cur + sizeof(WORD) > src_end)
        return STATUS_BAD_COMPRESSION_BUFFER;

    /* skip over chunks with a distance >= 0x1000 to the destination offset */
    while (offset >= 0x1000 && src_cur + sizeof(WORD) <= src_end)
    {
        chunk_header = *(WORD *)src_cur;
        src_cur += sizeof(WORD);
        if (!chunk_header) goto out;
        chunk_size = (chunk_header & 0xfff) + 1;

        if (src_cur + chunk_size > src_end)
            return STATUS_BAD_COMPRESSION_BUFFER;

        src_cur += chunk_size;
        offset  -= 0x1000;
    }

    /* handle partially included chunk */
    if (offset && src_cur + sizeof(WORD) <= src_end)
    {
        ULONG copy_len;

        chunk_header = *(WORD *)src_cur;
        src_cur += sizeof(WORD);
        if (!chunk_header) goto out;
        chunk_size = (chunk_header & 0xfff) + 1;

        if (src_cur + chunk_size > src_end)
            return STATUS_BAD_COMPRESSION_BUFFER;

        if (dst_cur >= dst_end)
            goto out;

        copy_len = min(0x1000 - offset, (ULONG)(dst_end - dst_cur));

        if (chunk_header & 0x8000)
        {
            ULONG decomp_len, avail;

            /* compressed chunk */
            if (!workspace) return STATUS_ACCESS_VIOLATION;
            ptr = lznt1_decompress_chunk(workspace, 0x1000, src_cur, chunk_size);
            if (!ptr) return STATUS_BAD_COMPRESSION_BUFFER;
            decomp_len = ptr - workspace;
            if (decomp_len < 0x1000)
                memset(workspace + decomp_len, 0, 0x1000 - decomp_len);
            avail = decomp_len - offset;
            if (avail < copy_len) copy_len = avail;
            memcpy(dst_cur, workspace + offset, copy_len);
            dst_cur += copy_len;
        }
        else
        {
            /* uncompressed chunk */
            if (is_fragment)
            {
                if (chunk_size < offset + copy_len)
                    return STATUS_BAD_COMPRESSION_BUFFER;
                memcpy(dst_cur, src_cur + offset, copy_len);
                dst_cur += copy_len;
            }
            else if (chunk_size > offset)
            {
                block_size = min(chunk_size - offset, (ULONG)(dst_end - dst_cur));
                memcpy(dst_cur, src_cur + offset, block_size);
                dst_cur += block_size;
            }
        }

        src_cur += chunk_size;
    }

    /* handle remaining chunks */
    while (src_cur + sizeof(WORD) <= src_end)
    {
        chunk_header = *(WORD *)src_cur;
        src_cur += sizeof(WORD);
        if (!chunk_header) goto out;
        chunk_size = (chunk_header & 0xfff) + 1;

        if (src_cur + chunk_size > src_end)
            return STATUS_BAD_COMPRESSION_BUFFER;

        /* fill space with padding when the previous chunk was decompressed
         * to less than 4096 bytes. no padding is needed for the last chunk
         * or when the next chunk is truncated */
        block_size = ((dst_cur - dst) + offset) & 0xfff;
        if (block_size)
        {
            block_size = 0x1000 - block_size;
            if (dst_cur + block_size >= dst_end)
                goto out;
            memset(dst_cur, 0, block_size);
            dst_cur += block_size;
        }

        if (dst_cur >= dst_end)
            goto out;

        if (chunk_header & 0x8000)
        {
            /* compressed chunk */
            dst_cur = lznt1_decompress_chunk(dst_cur, dst_end - dst_cur, src_cur, chunk_size);
            if (!dst_cur) return STATUS_BAD_COMPRESSION_BUFFER;
        }
        else
        {
            /* uncompressed chunk */
            if (is_fragment)
            {
                ULONG copy_len = min(0x1000, (ULONG)(dst_end - dst_cur));
                if (chunk_size < copy_len)
                    return STATUS_BAD_COMPRESSION_BUFFER;
                memcpy(dst_cur, src_cur, copy_len);
                dst_cur += copy_len;
            }
            else
            {
                block_size = min(chunk_size, (ULONG)(dst_end - dst_cur));
                memcpy(dst_cur, src_cur, block_size);
                dst_cur += block_size;
            }
        }

        src_cur += chunk_size;
    }

out:
    if (final_size)
        *final_size = dst_cur - dst;

    return STATUS_SUCCESS;

}

/******************************************************************************
 *  RtlDecompressFragment	[NTDLL.@]
 */
NTSTATUS WINAPI RtlDecompressFragment(USHORT format, PUCHAR uncompressed, ULONG uncompressed_size,
                               PUCHAR compressed, ULONG compressed_size, ULONG offset,
                               PULONG final_size, PVOID workspace)
{
    TRACE("0x%04x, %p, %lu, %p, %lu, %lu, %p, %p\n", format, uncompressed,
          uncompressed_size, compressed, compressed_size, offset, final_size, workspace);

    switch (format & COMPRESSION_FORMAT_MASK)
    {
        case COMPRESSION_FORMAT_LZNT1:
            return lznt1_decompress(uncompressed, uncompressed_size, compressed,
                                    compressed_size, offset, final_size, workspace, TRUE);

        case COMPRESSION_FORMAT_NONE:
        case COMPRESSION_FORMAT_DEFAULT:
            return STATUS_INVALID_PARAMETER;

        default:
            FIXME("format %u not implemented\n", format);
            return STATUS_UNSUPPORTED_COMPRESSION;
    }
}


/******************************************************************************
 *  RtlDecompressBuffer		[NTDLL.@]
 */
NTSTATUS WINAPI RtlDecompressBuffer(USHORT format, PUCHAR uncompressed, ULONG uncompressed_size,
                                    PUCHAR compressed, ULONG compressed_size, PULONG final_size)
{
    TRACE("0x%04x, %p, %lu, %p, %lu, %p\n", format, uncompressed,
        uncompressed_size, compressed, compressed_size, final_size);

    switch (format & COMPRESSION_FORMAT_MASK)
    {
        case COMPRESSION_FORMAT_LZNT1:
            return lznt1_decompress(uncompressed, uncompressed_size, compressed,
                                    compressed_size, 0, final_size, NULL, FALSE);

        case COMPRESSION_FORMAT_NONE:
        case COMPRESSION_FORMAT_DEFAULT:
            return STATUS_INVALID_PARAMETER;

        default:
            FIXME("format %u not implemented\n", format);
            return STATUS_UNSUPPORTED_COMPRESSION;
    }
}

/******************************************************************************
 * RtlGetCurrentTransaction [NTDLL.@]
 */
HANDLE WINAPI RtlGetCurrentTransaction(void)
{
    FIXME("() :stub\n");
    return NULL;
}

/******************************************************************************
 * RtlSetCurrentTransaction [NTDLL.@]
 */
BOOL WINAPI RtlSetCurrentTransaction(HANDLE new_transaction)
{
    FIXME("(%p) :stub\n", new_transaction);
    return FALSE;
}

/**********************************************************************
 *           RtlGetCurrentProcessorNumberEx [NTDLL.@]
 */
void WINAPI RtlGetCurrentProcessorNumberEx(PROCESSOR_NUMBER *processor)
{
    static int warn_once;

    if (!warn_once++)
        FIXME("(%p) :semi-stub\n", processor);

    processor->Group = 0;
    processor->Number = NtGetCurrentProcessorNumber();
    processor->Reserved = 0;
}

static RTL_BALANCED_NODE *rtl_node_parent( RTL_BALANCED_NODE *node )
{
    return (RTL_BALANCED_NODE *)(node->ParentValue & ~(ULONG_PTR)RTL_BALANCED_NODE_RESERVED_PARENT_MASK);
}

static void rtl_set_node_parent( RTL_BALANCED_NODE *node, RTL_BALANCED_NODE *parent )
{
    node->ParentValue = (ULONG_PTR)parent | (node->ParentValue & RTL_BALANCED_NODE_RESERVED_PARENT_MASK);
}

static void rtl_rotate( RTL_RB_TREE *tree, RTL_BALANCED_NODE *n, int right )
{
    RTL_BALANCED_NODE *child = n->Children[!right];
    RTL_BALANCED_NODE *parent = rtl_node_parent( n );

    if (!parent)                tree->root = child;
    else if (parent->Left == n) parent->Left = child;
    else                        parent->Right = child;

    n->Children[!right] = child->Children[right];
    if (n->Children[!right]) rtl_set_node_parent( n->Children[!right], n );
    child->Children[right] = n;
    rtl_set_node_parent( child, parent );
    rtl_set_node_parent( n, child );
}

static void rtl_flip_color( RTL_BALANCED_NODE *node )
{
    node->Red = !node->Red;
    node->Left->Red = !node->Left->Red;
    node->Right->Red = !node->Right->Red;
}

/*********************************************************************
 *           RtlRbInsertNodeEx [NTDLL.@]
 */
void WINAPI RtlRbInsertNodeEx( RTL_RB_TREE *tree, RTL_BALANCED_NODE *parent, BOOLEAN right, RTL_BALANCED_NODE *node )
{
    RTL_BALANCED_NODE *grandparent;

    TRACE( "tree %p, parent %p, right %d, node %p.\n", tree, parent, right, node );

    node->ParentValue = (ULONG_PTR)parent;
    node->Left = NULL;
    node->Right = NULL;

    if (!parent)
    {
        tree->root = tree->min = node;
        return;
    }
    if (right > 1)
    {
        ERR( "right %d.\n", right );
        return;
    }
    if (parent->Children[right])
    {
        ERR( "parent %p, right %d, child %p.\n", parent, right, parent->Children[right] );
        return;
    }

    node->Red = 1;
    parent->Children[right] = node;
    if (tree->min == parent && parent->Left == node) tree->min = node;
    grandparent = rtl_node_parent( parent );
    while (parent->Red)
    {
        right = (parent == grandparent->Right);
        if (grandparent->Children[!right] && grandparent->Children[!right]->Red)
        {
            node = grandparent;
            rtl_flip_color( node );
            if (!(parent = rtl_node_parent( node ))) break;
            grandparent = rtl_node_parent( parent );
            continue;
        }
        if (node == parent->Children[!right])
        {
            node = parent;
            rtl_rotate( tree, node, right );
            parent = rtl_node_parent( node );
            grandparent = rtl_node_parent( parent );
        }
        parent->Red = 0;
        grandparent->Red = 1;
        rtl_rotate( tree, grandparent, !right );
    }
    tree->root->Red = 0;
}

/*********************************************************************
 *           RtlRbRemoveNode [NTDLL.@]
 */
void WINAPI RtlRbRemoveNode( RTL_RB_TREE *tree, RTL_BALANCED_NODE *node )
{
    RTL_BALANCED_NODE *iter = NULL, *child, *parent, *w;
    BOOL need_fixup;
    int right;

    TRACE( "tree %p, node %p.\n", tree, node );

    if (node->Right && (node->Left || tree->min == node))
    {
        for (iter = node->Right; iter->Left; iter = iter->Left)
            ;
        if (tree->min == node) tree->min = iter;
    }
    else if (tree->min == node) tree->min = rtl_node_parent( node );
    if (!iter || !node->Left) iter = node;

    child = iter->Left ? iter->Left : iter->Right;

    if (!(parent = rtl_node_parent( iter ))) tree->root = child;
    else if (iter == parent->Left)           parent->Left = child;
    else                                     parent->Right = child;

    if (child) rtl_set_node_parent( child, parent );

    need_fixup = !iter->Red;

    if (node != iter)
    {
        *iter = *node;
        if (!(w = rtl_node_parent( iter ))) tree->root = iter;
        else if (node == w->Left)           w->Left = iter;
        else                                w->Right = iter;

        if (iter->Right) rtl_set_node_parent( iter->Right, iter );
        if (iter->Left)  rtl_set_node_parent( iter->Left, iter );
        if (parent == node) parent = iter;
    }

    if (!need_fixup)
    {
        if (tree->root) tree->root->Red = 0;
        return;
    }

    while (parent && !(child && child->Red))
    {
        right = (child == parent->Right);
        w = parent->Children[!right];
        if (w->Red)
        {
            w->Red = 0;
            parent->Red = 1;
            rtl_rotate( tree, parent, right );
            w = parent->Children[!right];
        }
        if ((w->Left && w->Left->Red) || (w->Right && w->Right->Red))
        {
            if (!(w->Children[!right] && w->Children[!right]->Red))
            {
                w->Children[right]->Red = 0;
                w->Red = 1;
                rtl_rotate( tree, w, !right );
                w = parent->Children[!right];
            }
            w->Red = parent->Red;
            parent->Red = 0;
            if (w->Children[!right]) w->Children[!right]->Red = 0;
            rtl_rotate( tree, parent, right );
            child = NULL;
            break;
        }
        w->Red = 1;
        child = parent;
        parent = rtl_node_parent( child );
    }
    if (child) child->Red = 0;
    if (tree->root) tree->root->Red = 0;
}

/***********************************************************************
 *           RtlInitializeGenericTableAvl  (NTDLL.@)
 */
void WINAPI RtlInitializeGenericTableAvl(PRTL_AVL_TABLE table, PRTL_AVL_COMPARE_ROUTINE compare,
                                         PRTL_AVL_ALLOCATE_ROUTINE allocate, PRTL_AVL_FREE_ROUTINE free, void *context)
{
    FIXME("%p %p %p %p %p: stub\n", table, compare, allocate, free, context);
}

/******************************************************************************
 *           RtlEnumerateGenericTableWithoutSplayingAvl  (NTDLL.@)
 */
void * WINAPI RtlEnumerateGenericTableWithoutSplayingAvl(RTL_AVL_TABLE *table, PVOID *previous)
{
    static int warn_once;

    if (!warn_once++)
        FIXME("(%p, %p) stub!\n", table, previous);
    return NULL;
}

/******************************************************************************
 *  RtlNumberGenericTableElementsAvl  (NTDLL.@)
 */
ULONG WINAPI RtlNumberGenericTableElementsAvl(RTL_AVL_TABLE *table)
{
    FIXME("(%p) stub!\n", table);
    return 0;
}

/***********************************************************************
 *           RtlInsertElementGenericTableAvl  (NTDLL.@)
 */
void WINAPI RtlInsertElementGenericTableAvl(PRTL_AVL_TABLE table, void *buffer, ULONG size, BOOL *element)
{
    FIXME("%p %p %lu %p: stub\n", table, buffer, size, element);
}

/******************************************************************************
 *           RtlLookupElementGenericTableAvl  (NTDLL.@)
 */
void * WINAPI RtlLookupElementGenericTableAvl(PRTL_AVL_TABLE table, void *buffer)
{
    FIXME("(%p, %p) stub!\n", table, buffer);
    return NULL;
}

/******************************************************************************
 *           RtlDeleteElementGenericTableAvl  (NTDLL.@)
 */
BOOLEAN WINAPI RtlDeleteElementGenericTableAvl(PRTL_AVL_TABLE table, void *buffer)
{
    FIXME("(%p, %p) stub!\n", table, buffer);
    return FALSE;
}

/*********************************************************************
 *           RtlQueryProcessPlaceholderCompatibilityMode [NTDLL.@]
 */
char WINAPI RtlQueryProcessPlaceholderCompatibilityMode(void)
{
    FIXME("stub\n");
    return PHCM_APPLICATION_DEFAULT;
}

/*********************************************************************
 *           RtlGetDeviceFamilyInfoEnum [NTDLL.@]
 */
void WINAPI RtlGetDeviceFamilyInfoEnum(ULONGLONG *version, DWORD *family, DWORD *form)
{
    FIXME("%p %p %p: stub\n", version, family, form);

    if (version) *version = 0;
    if (family) *family = DEVICEFAMILYINFOENUM_DESKTOP;
    if (form) *form = DEVICEFAMILYDEVICEFORM_UNKNOWN;
}

/*********************************************************************
 *           RtlConvertDeviceFamilyInfoToString [NTDLL.@]
 */
DWORD WINAPI RtlConvertDeviceFamilyInfoToString(DWORD *device_family_size, DWORD *device_form_size,
                                                WCHAR *device_family, WCHAR *device_form)
{
    static const WCHAR *windows_desktop = L"Windows.Desktop";
    static const WCHAR *unknown_form = L"Unknown";
    DWORD family_length, form_length;

    TRACE("%p %p %p %p\n", device_family_size, device_form_size, device_family, device_form);

    family_length = (wcslen(windows_desktop) + 1) * sizeof(WCHAR);
    form_length = (wcslen(unknown_form) + 1) * sizeof(WCHAR);

    if (*device_family_size < family_length || *device_form_size < form_length)
    {
        *device_family_size = family_length;
        *device_form_size = form_length;
        return STATUS_BUFFER_TOO_SMALL;
    }

    memcpy(device_family, windows_desktop, family_length);
    memcpy(device_form, unknown_form, form_length);
    return STATUS_SUCCESS;
}


/*************************************************************************
 *      RtlRunEncodeUnicodeString   (NTDLL.@)
 */
void WINAPI RtlRunEncodeUnicodeString( UCHAR *seed, UNICODE_STRING *str )
{
    BYTE *bytes;
    USHORT i;

    if (!seed || !str || !str->Buffer || !str->Length) return;

    if (!*seed)
    {
        LARGE_INTEGER now;
        NtQuerySystemTime( &now );
        *seed = (UCHAR)((now.LowPart ^ (now.LowPart >> 8)) & 0x7f);
        if (!*seed) *seed = 1;
    }

    bytes = (BYTE *)str->Buffer;
    bytes[0] ^= (*seed | 0x43);
    for (i = 1; i < str->Length; i++)
        bytes[i] ^= (bytes[i - 1] ^ *seed);
}


/*************************************************************************
 *      RtlRunDecodeUnicodeString   (NTDLL.@)
 */
void WINAPI RtlRunDecodeUnicodeString( UCHAR seed, UNICODE_STRING *str )
{
    BYTE *bytes;
    USHORT i;

    if (!str || !str->Buffer || !str->Length) return;

    bytes = (BYTE *)str->Buffer;
    for (i = str->Length - 1; i > 0; i--)
        bytes[i] ^= (bytes[i - 1] ^ seed);
    bytes[0] ^= (seed | 0x43);
}


static ULONG crc32_tables[4][256];
static LONG crc32_tables_state;

static void init_crc32_tables( void )
{
    if (ReadAcquire( &crc32_tables_state ) == 2) return;
    if (!InterlockedCompareExchange( &crc32_tables_state, 1, 0 ))
    {
        unsigned int i, k;
        for (i = 0; i < 256; i++)
        {
            ULONG c = i;
            for (k = 0; k < 8; k++)
                c = (c >> 1) ^ (0xedb88320u & (ULONG)(-(LONG)(c & 1)));
            crc32_tables[0][i] = c;
        }
        for (k = 1; k < 4; k++)
        {
            for (i = 0; i < 256; i++)
            {
                ULONG c = crc32_tables[k - 1][i];
                crc32_tables[k][i] = (c >> 8) ^ crc32_tables[0][c & 0xff];
            }
        }
        WriteRelease( &crc32_tables_state, 2 );
    }
    else
    {
        while (ReadAcquire( &crc32_tables_state ) != 2) YieldProcessor();
    }
}

static ULONGLONG crc64_tables[4][256];
static LONG crc64_tables_state;

static void init_crc64_tables( void )
{
    if (ReadAcquire( &crc64_tables_state ) == 2) return;
    if (!InterlockedCompareExchange( &crc64_tables_state, 1, 0 ))
    {
        unsigned int i, k;
        for (i = 0; i < 256; i++)
        {
            ULONGLONG c = i;
            for (k = 0; k < 8; k++)
                c = (c >> 1) ^ (0xc96c5795d7870f42ULL & (ULONGLONG)(-(LONGLONG)(c & 1)));
            crc64_tables[0][i] = c;
        }
        for (k = 1; k < 4; k++)
        {
            for (i = 0; i < 256; i++)
            {
                ULONGLONG c = crc64_tables[k - 1][i];
                crc64_tables[k][i] = (c >> 8) ^ crc64_tables[0][c & 0xff];
            }
        }
        WriteRelease( &crc64_tables_state, 2 );
    }
    else
    {
        while (ReadAcquire( &crc64_tables_state ) != 2) YieldProcessor();
    }
}

/*************************************************************************
 *      RtlCrc32   (NTDLL.@)
 */
ULONG WINAPI RtlCrc32( const void *buffer, SIZE_T size, ULONG initial )
{
    typedef ULONG DECLSPEC_ALIGN(1) unaligned_u32;
    const BYTE *p = buffer;
    ULONG crc = ~initial;

    if (!size) return initial;
    init_crc32_tables();

    while (size >= 4)
    {
        crc ^= *(const unaligned_u32 *)p;
        crc = crc32_tables[3][crc & 0xff] ^
              crc32_tables[2][(crc >> 8) & 0xff] ^
              crc32_tables[1][(crc >> 16) & 0xff] ^
              crc32_tables[0][crc >> 24];
        p += 4;
        size -= 4;
    }
    while (size--)
        crc = (crc >> 8) ^ crc32_tables[0][(crc ^ *p++) & 0xff];
    return ~crc;
}


/*************************************************************************
 *      RtlCrc64   (NTDLL.@)
 */
ULONGLONG WINAPI RtlCrc64( const void *buffer, SIZE_T size, ULONGLONG initial )
{
    typedef ULONG DECLSPEC_ALIGN(1) unaligned_u32;
    const BYTE *p = buffer;
    ULONGLONG crc = ~initial;

    if (!size) return initial;
    init_crc64_tables();

    while (size >= 4)
    {
        crc ^= (ULONGLONG)*(const unaligned_u32 *)p;
        crc = (crc >> 32) ^
              crc64_tables[3][crc & 0xff] ^
              crc64_tables[2][(crc >> 8) & 0xff] ^
              crc64_tables[1][(crc >> 16) & 0xff] ^
              crc64_tables[0][(crc >> 24) & 0xff];
        p += 4;
        size -= 4;
    }
    while (size--)
        crc = (crc >> 8) ^ crc64_tables[0][(crc ^ *p++) & 0xff];
    return ~crc;
}


/*************************************************************************
 *      RtlCopyMappedMemory   (NTDLL.@)
 */
NTSTATUS WINAPI RtlCopyMappedMemory( void *dst, const void *src, SIZE_T size )
{
    memcpy( dst, src, size );
    return STATUS_SUCCESS;
}


#ifdef _WIN64
/*************************************************************************
 *      RtlFillMemoryNonTemporal   (NTDLL.@)
 */
void WINAPI RtlFillMemoryNonTemporal( void *dst, SIZE_T size, UCHAR value )
{
    memset( dst, value, size );
}
#endif


/*************************************************************************
 *      RtlEqualWnfChangeStamps   (NTDLL.@)
 */
BOOLEAN WINAPI RtlEqualWnfChangeStamps( ULONG stamp1, ULONG stamp2 )
{
    return stamp1 == stamp2;
}


/*************************************************************************
 *      RtlAreLongPathsEnabled   (NTDLL.@)
 */
BOOLEAN WINAPI RtlAreLongPathsEnabled( void )
{
    return FALSE;
}


/*************************************************************************
 *      RtlGetCurrentProcessorNumber   (NTDLL.@)
 */
ULONG WINAPI RtlGetCurrentProcessorNumber( void )
{
    return NtGetCurrentProcessorNumber();
}


/*************************************************************************
 *      RtlGetCurrentServiceSessionId   (NTDLL.@)
 */
ULONG WINAPI RtlGetCurrentServiceSessionId( void )
{
    return 0;
}


/*************************************************************************
 *      RtlGetSuiteMask   (NTDLL.@)
 */
ULONG WINAPI RtlGetSuiteMask( void )
{
    return user_shared_data->SuiteMask;
}


/*************************************************************************
 *      RtlGetNtSystemRoot   (NTDLL.@)
 */
PWSTR WINAPI RtlGetNtSystemRoot( void )
{
    return user_shared_data->NtSystemRoot;
}


/*************************************************************************
 *      RtlEthernetAddressToStringA   (NTDLL.@)
 */
char * WINAPI RtlEthernetAddressToStringA( const BYTE *addr, char *str )
{
    static const char hex[] = "0123456789ABCDEF";
    char *p = str;
    int i;

    if (!addr || !str) return str;
    for (i = 0; i < 6; i++)
    {
        if (i) *p++ = '-';
        *p++ = hex[(addr[i] >> 4) & 0xf];
        *p++ = hex[addr[i] & 0xf];
    }
    *p = 0;
    return p;
}


/*************************************************************************
 *      RtlEthernetAddressToStringW   (NTDLL.@)
 */
WCHAR * WINAPI RtlEthernetAddressToStringW( const BYTE *addr, WCHAR *str )
{
    static const WCHAR hex[] = L"0123456789ABCDEF";
    WCHAR *p = str;
    int i;

    if (!addr || !str) return str;
    for (i = 0; i < 6; i++)
    {
        if (i) *p++ = '-';
        *p++ = hex[(addr[i] >> 4) & 0xf];
        *p++ = hex[addr[i] & 0xf];
    }
    *p = 0;
    return p;
}


static int parse_hex_digit( WCHAR c )
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}


/*************************************************************************
 *      RtlEthernetStringToAddressA   (NTDLL.@)
 */
NTSTATUS WINAPI RtlEthernetStringToAddressA( const char *str, const char **terminator, BYTE *addr )
{
    const char *p = str;
    char sep = 0;
    BYTE out[6];
    int i;

    if (!str || !addr) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < 6; i++)
    {
        int hi = parse_hex_digit( (unsigned char)p[0] );
        int lo = (hi >= 0) ? parse_hex_digit( (unsigned char)p[1] ) : -1;
        if (hi < 0 || lo < 0)
        {
            if (terminator) *terminator = p;
            return STATUS_INVALID_PARAMETER;
        }
        out[i] = (BYTE)((hi << 4) | lo);
        p += 2;
        if (i < 5)
        {
            if (!sep)
            {
                if (*p != '-' && *p != ':')
                {
                    if (terminator) *terminator = p;
                    return STATUS_INVALID_PARAMETER;
                }
                sep = *p;
            }
            else if (*p != sep)
            {
                if (terminator) *terminator = p;
                return STATUS_INVALID_PARAMETER;
            }
            p++;
        }
    }
    memcpy( addr, out, 6 );
    if (terminator) *terminator = p;
    return STATUS_SUCCESS;
}


/*************************************************************************
 *      RtlEthernetStringToAddressW   (NTDLL.@)
 */
NTSTATUS WINAPI RtlEthernetStringToAddressW( const WCHAR *str, const WCHAR **terminator, BYTE *addr )
{
    const WCHAR *p = str;
    WCHAR sep = 0;
    BYTE out[6];
    int i;

    if (!str || !addr) return STATUS_INVALID_PARAMETER;
    for (i = 0; i < 6; i++)
    {
        int hi = parse_hex_digit( p[0] );
        int lo = (hi >= 0) ? parse_hex_digit( p[1] ) : -1;
        if (hi < 0 || lo < 0)
        {
            if (terminator) *terminator = p;
            return STATUS_INVALID_PARAMETER;
        }
        out[i] = (BYTE)((hi << 4) | lo);
        p += 2;
        if (i < 5)
        {
            if (!sep)
            {
                if (*p != '-' && *p != ':')
                {
                    if (terminator) *terminator = p;
                    return STATUS_INVALID_PARAMETER;
                }
                sep = *p;
            }
            else if (*p != sep)
            {
                if (terminator) *terminator = p;
                return STATUS_INVALID_PARAMETER;
            }
            p++;
        }
    }
    memcpy( addr, out, 6 );
    if (terminator) *terminator = p;
    return STATUS_SUCCESS;
}


/* Clean-room NT Prefix Table (Pfx*) implementation */
typedef struct _RTL_PFX_TABLE_ENTRY
{
    SHORT NodeTypeCode;
    SHORT NameLength;
    struct _RTL_PFX_TABLE_ENTRY *NextPrefixTree;
    RTL_SPLAY_LINKS Links;
    STRING *Prefix;
} RTL_PFX_TABLE_ENTRY;

typedef struct _RTL_PFX_TABLE
{
    SHORT NodeTypeCode;
    SHORT NameLength;
    RTL_PFX_TABLE_ENTRY *NextPrefixTree;
} RTL_PFX_TABLE;


/*************************************************************************
 *      PfxInitialize   (NTDLL.@)
 */
void WINAPI PfxInitialize( RTL_PFX_TABLE *table )
{
    if (!table) return;
    table->NodeTypeCode = 0x0200;
    table->NameLength = 0;
    table->NextPrefixTree = (RTL_PFX_TABLE_ENTRY *)table;
}


/*************************************************************************
 *      PfxInsertPrefix   (NTDLL.@)
 */
BOOLEAN WINAPI PfxInsertPrefix( RTL_PFX_TABLE *table, STRING *prefix, RTL_PFX_TABLE_ENTRY *entry )
{
    RTL_PFX_TABLE_ENTRY *cur, *prev;

    if (!table || !prefix || !entry) return FALSE;
    prev = (RTL_PFX_TABLE_ENTRY *)table;
    for (cur = table->NextPrefixTree; cur && cur != (RTL_PFX_TABLE_ENTRY *)table; prev = cur, cur = cur->NextPrefixTree)
    {
        if (cur->Prefix && cur->Prefix->Length == prefix->Length &&
            !memcmp( cur->Prefix->Buffer, prefix->Buffer, prefix->Length ))
            return FALSE;
        if (cur->NameLength < (SHORT)prefix->Length) break;
    }
    entry->NodeTypeCode = 0x0201;
    entry->NameLength = (SHORT)prefix->Length;
    entry->Prefix = prefix;
    entry->Links.Parent = &entry->Links;
    entry->Links.LeftChild = NULL;
    entry->Links.RightChild = NULL;
    entry->NextPrefixTree = cur;
    prev->NextPrefixTree = entry;
    return TRUE;
}


/*************************************************************************
 *      PfxRemovePrefix   (NTDLL.@)
 */
void WINAPI PfxRemovePrefix( RTL_PFX_TABLE *table, RTL_PFX_TABLE_ENTRY *entry )
{
    RTL_PFX_TABLE_ENTRY *cur, *prev;

    if (!table || !entry) return;
    prev = (RTL_PFX_TABLE_ENTRY *)table;
    for (cur = table->NextPrefixTree; cur && cur != (RTL_PFX_TABLE_ENTRY *)table; prev = cur, cur = cur->NextPrefixTree)
    {
        if (cur == entry)
        {
            prev->NextPrefixTree = cur->NextPrefixTree;
            entry->NextPrefixTree = NULL;
            return;
        }
    }
}


/*************************************************************************
 *      PfxFindPrefix   (NTDLL.@)
 */
RTL_PFX_TABLE_ENTRY * WINAPI PfxFindPrefix( RTL_PFX_TABLE *table, STRING *full_name )
{
    RTL_PFX_TABLE_ENTRY *cur;

    if (!table || !full_name) return NULL;
    for (cur = table->NextPrefixTree; cur && cur != (RTL_PFX_TABLE_ENTRY *)table; cur = cur->NextPrefixTree)
    {
        if (cur->Prefix && cur->Prefix->Length <= full_name->Length &&
            !memcmp( cur->Prefix->Buffer, full_name->Buffer, cur->Prefix->Length ))
        {
            if (cur->Prefix->Length == full_name->Length ||
                full_name->Buffer[cur->Prefix->Length] == '\\' ||
                (cur->Prefix->Length > 0 && cur->Prefix->Buffer[cur->Prefix->Length - 1] == '\\'))
                return cur;
        }
    }
    return NULL;
}


/* Secure memory cache callback stubs */
static RTL_SRWLOCK secure_mem_lock = RTL_SRWLOCK_INIT;
static void *secure_mem_callbacks[16];

/*************************************************************************
 *      RtlRegisterSecureMemoryCacheCallback   (NTDLL.@)
 */
NTSTATUS WINAPI RtlRegisterSecureMemoryCacheCallback( void *callback )
{
    size_t i;

    if (!callback) return STATUS_INVALID_PARAMETER;
    RtlAcquireSRWLockExclusive( &secure_mem_lock );
    for (i = 0; i < ARRAY_SIZE(secure_mem_callbacks); i++)
    {
        if (!secure_mem_callbacks[i])
        {
            secure_mem_callbacks[i] = callback;
            RtlReleaseSRWLockExclusive( &secure_mem_lock );
            return STATUS_SUCCESS;
        }
    }
    RtlReleaseSRWLockExclusive( &secure_mem_lock );
    return STATUS_INSUFFICIENT_RESOURCES;
}


/*************************************************************************
 *      RtlDeregisterSecureMemoryCacheCallback   (NTDLL.@)
 */
NTSTATUS WINAPI RtlDeregisterSecureMemoryCacheCallback( void *callback )
{
    size_t i;

    if (!callback) return STATUS_INVALID_PARAMETER;
    RtlAcquireSRWLockExclusive( &secure_mem_lock );
    for (i = 0; i < ARRAY_SIZE(secure_mem_callbacks); i++)
    {
        if (secure_mem_callbacks[i] == callback)
        {
            secure_mem_callbacks[i] = NULL;
            RtlReleaseSRWLockExclusive( &secure_mem_lock );
            return STATUS_SUCCESS;
        }
    }
    RtlReleaseSRWLockExclusive( &secure_mem_lock );
    return STATUS_NOT_FOUND;
}


/*************************************************************************
 *      RtlFlushSecureMemoryCache   (NTDLL.@)
 */
BOOLEAN WINAPI RtlFlushSecureMemoryCache( void *addr, SIZE_T length )
{
    typedef NTSTATUS (WINAPI *secure_cb_t)( void *, SIZE_T );
    size_t i;
    BOOLEAN called = FALSE;

    RtlAcquireSRWLockShared( &secure_mem_lock );
    for (i = 0; i < ARRAY_SIZE(secure_mem_callbacks); i++)
    {
        if (secure_mem_callbacks[i])
        {
            ((secure_cb_t)secure_mem_callbacks[i])( addr, length );
            called = TRUE;
        }
    }
    RtlReleaseSRWLockShared( &secure_mem_lock );
    return called;
}

/*************************************************************************
 *      DbgPrompt   (NTDLL.@)
 */
ULONG WINAPI DbgPrompt( const char *prompt, char *response, ULONG max_len )
{
    TRACE( "(%s, %p, %lu)\n", debugstr_a(prompt), response, max_len );
    if (response && max_len) response[0] = '\0';
    return 0;
}

/*************************************************************************
 *      RtlFinalReleaseOutOfProcessMemoryStream   (NTDLL.@)
 */
void WINAPI RtlFinalReleaseOutOfProcessMemoryStream( void *stream )
{
    TRACE( "(%p)\n", stream );
}

/*************************************************************************
 *      RtlQueryInterfaceMemoryStream   (NTDLL.@)
 */
HRESULT WINAPI RtlQueryInterfaceMemoryStream( void *stream, const GUID *iid, void **out )
{
    TRACE( "(%p, %s, %p)\n", stream, debugstr_guid(iid), out );
    return E_NOTIMPL;
}

/*************************************************************************
 *      RtlReadMemoryStream   (NTDLL.@)
 */
HRESULT WINAPI RtlReadMemoryStream( void *stream, void *buffer, ULONG size, ULONG *bytes_read )
{
    TRACE( "(%p, %p, %lu, %p)\n", stream, buffer, size, bytes_read );
    return E_NOTIMPL;
}

/*************************************************************************
 *      RtlReadOutOfProcessMemoryStream   (NTDLL.@)
 */
HRESULT WINAPI RtlReadOutOfProcessMemoryStream( void *stream, void *buffer, ULONG size, ULONG *bytes_read )
{
    TRACE( "(%p, %p, %lu, %p)\n", stream, buffer, size, bytes_read );
    return E_NOTIMPL;
}

/*************************************************************************
 *      RtlReleaseMemoryStream   (NTDLL.@)
 */
ULONG WINAPI RtlReleaseMemoryStream( void *stream )
{
    TRACE( "(%p)\n", stream );
    return 0;
}

/*************************************************************************
 *      RtlRevertMemoryStream   (NTDLL.@)
 */
HRESULT WINAPI RtlRevertMemoryStream( void *stream )
{
    TRACE( "(%p)\n", stream );
    return E_NOTIMPL;
}

/*************************************************************************
 *      RtlWriteMemoryStream   (NTDLL.@)
 */
HRESULT WINAPI RtlWriteMemoryStream( void *stream, const void *buffer, ULONG size, ULONG *bytes_written )
{
    TRACE( "(%p, %p, %lu, %p)\n", stream, buffer, size, bytes_written );
    return E_NOTIMPL;
}
