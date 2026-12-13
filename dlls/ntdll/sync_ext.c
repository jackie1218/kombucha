/*
 * NtDll Extended Synchronization, Generic Table, AVL, UMS, PointerMapping, and PropertyStore
 *
 * Copyright 2026 Wine contributors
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
#include <string.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winnt.h"
#include "winternl.h"
#include "ntdll_misc.h"
#include "ddk/ntifs.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

/* =====================================================================
 * AVL / GenericTable extensions
 * ===================================================================== */

void WINAPI RtlAvlInsertNodeEx( void *table, void *parent, BOOLEAN right, void *node )
{
    FIXME( "(%p, %p, %u, %p): stub\n", table, parent, right, node );
}

void WINAPI RtlAvlRemoveNode( void *table, void *node )
{
    FIXME( "(%p, %p): stub\n", table, node );
}

BOOLEAN WINAPI RtlDeleteElementGenericTableAvlEx( PRTL_AVL_TABLE table, void *node )
{
    FIXME( "(%p, %p): stub\n", table, node );
    return FALSE;
}

void * WINAPI RtlEnumerateGenericTableAvl( PRTL_AVL_TABLE table, BOOLEAN restart )
{
    FIXME( "(%p, %u): stub\n", table, restart );
    return NULL;
}

void * WINAPI RtlEnumerateGenericTableLikeADirectory( PRTL_AVL_TABLE table, void *match_fn,
                                                      void *match_data, ULONG next_flag,
                                                      void **restart_key, ULONG *delete_count,
                                                      void *buffer )
{
    FIXME( "(%p, %p, %p, %lu, %p, %p, %p): stub\n", table, match_fn, match_data, next_flag,
           restart_key, delete_count, buffer );
    return NULL;
}

void * WINAPI RtlGetElementGenericTableAvl( PRTL_AVL_TABLE table, ULONG index )
{
    FIXME( "(%p, %lu): stub\n", table, index );
    return NULL;
}

void * WINAPI RtlInsertElementGenericTableFull( PRTL_GENERIC_TABLE table, void *buffer, ULONG size,
                                                BOOLEAN *new_element, void *node_or_parent, ULONG search_result )
{
    return RtlInsertElementGenericTable( table, buffer, size, new_element );
}

void * WINAPI RtlInsertElementGenericTableFullAvl( PRTL_AVL_TABLE table, void *buffer, ULONG size,
                                                   BOOLEAN *new_element, void *node_or_parent, ULONG search_result )
{
    FIXME( "(%p, %p, %lu, %p, %p, %lu): stub\n", table, buffer, size, new_element, node_or_parent, search_result );
    if (new_element) *new_element = FALSE;
    return NULL;
}

BOOLEAN WINAPI RtlIsGenericTableEmptyAvl( PRTL_AVL_TABLE table )
{
    return !table || table->NumberGenericTableElements == 0;
}

void * WINAPI RtlLookupElementGenericTableFull( PRTL_GENERIC_TABLE table, void *buffer,
                                                void **node_or_parent, ULONG *search_result )
{
    void *found = RtlLookupElementGenericTable( table, buffer );
    if (node_or_parent) *node_or_parent = found;
    if (search_result) *search_result = found ? 1 : 0;
    return found;
}

void * WINAPI RtlLookupElementGenericTableFullAvl( PRTL_AVL_TABLE table, void *buffer,
                                                   void **node_or_parent, ULONG *search_result )
{
    if (node_or_parent) *node_or_parent = NULL;
    if (search_result) *search_result = 0;
    return NULL;
}

void * WINAPI RtlLookupFirstMatchingElementGenericTableAvl( PRTL_AVL_TABLE table, void *buffer, void **restart_key )
{
    if (restart_key) *restart_key = NULL;
    return NULL;
}

/* =====================================================================
 * Synchronization, Timer, Lock, Barrier, Atom extensions
 * ===================================================================== */

BOOLEAN WINAPI RtlBarrierForDelete( RTL_BARRIER *barrier, ULONG flags )
{
    return RtlBarrier( barrier, flags );
}

NTSTATUS WINAPI RtlCancelTimer( HANDLE queue, HANDLE timer )
{
    return RtlDeleteTimer( queue, timer, NULL );
}

NTSTATUS WINAPI RtlDeleteTimerQueue( HANDLE queue )
{
    return RtlDeleteTimerQueueEx( queue, NULL );
}

void WINAPI RtlCheckForOrphanedCriticalSections( HANDLE thread )
{
    TRACE( "(%p)\n", thread );
}

void WINAPI RtlEnableEarlyCriticalSectionEventCreation( void )
{
    TRACE( "()\n" );
}

HANDLE WINAPI RtlQueryCriticalSectionOwner( ULONG_PTR event_handle, BOOLEAN check_all )
{
    TRACE( "(%Ix, %u)\n", event_handle, check_all );
    return NULL;
}

void WINAPI RtlpNotOwnerCriticalSection( RTL_CRITICAL_SECTION *crit )
{
    TRACE( "(%p)\n", crit );
}

BOOLEAN WINAPI RtlTryAcquirePebLock( void )
{
    RtlAcquirePebLock();
    return TRUE;
}

BOOLEAN WINAPI RtlTryConvertSRWLockSharedToExclusiveOrRelease( RTL_SRWLOCK *lock )
{
    if (!lock) return FALSE;
    RtlReleaseSRWLockShared( lock );
    return RtlTryAcquireSRWLockExclusive( lock );
}

void WINAPI RtlUpdateClonedCriticalSection( RTL_CRITICAL_SECTION *crit )
{
    if (crit) RtlInitializeCriticalSection( crit );
}

void WINAPI RtlUpdateClonedSRWLock( RTL_SRWLOCK *lock, ULONG shared )
{
    if (lock) RtlInitializeSRWLock( lock );
}

void WINAPI RtlWakeAddressAllNoFence( const void *addr )
{
    RtlWakeAddressAll( addr );
}

void WINAPI RtlWakeAddressSingleNoFence( const void *addr )
{
    RtlWakeAddressSingle( addr );
}

NTSTATUS WINAPI RtlDelayExecution( BOOLEAN alertable, const LARGE_INTEGER *interval )
{
    return NtDelayExecution( alertable, interval );
}

void WINAPI RtlLockCurrentThread( void )
{
}

void WINAPI RtlUnlockCurrentThread( void )
{
}

BOOLEAN WINAPI RtlGetIntegerAtom( const WCHAR *name, RTL_ATOM *atom )
{
    ULONG val = 0;

    if (!name) return FALSE;
    if (((ULONG_PTR)name >> 16) == 0)
    {
        val = (ULONG)(ULONG_PTR)name;
        if (!val || val >= 0xc000) return FALSE;
        if (atom) *atom = (RTL_ATOM)val;
        return TRUE;
    }
    if (name[0] != '#') return FALSE;
    name++;
    if (!*name) return FALSE;
    while (*name)
    {
        if (*name < '0' || *name > '9') return FALSE;
        val = val * 10 + (*name - '0');
        if (val >= 0xc000) return FALSE;
        name++;
    }
    if (!val) return FALSE;
    if (atom) *atom = (RTL_ATOM)val;
    return TRUE;
}

/* =====================================================================
 * PointerMapping & PropertyStore
 * ===================================================================== */

typedef struct _KV_ENTRY
{
    struct _KV_ENTRY *next;
    void *key;
    void *value;
} KV_ENTRY;

static RTL_SRWLOCK ptr_map_lock = RTL_SRWLOCK_INIT;
static KV_ENTRY *ptr_map_head = NULL;

static RTL_SRWLOCK prop_store_lock = RTL_SRWLOCK_INIT;
static KV_ENTRY *prop_store_head = NULL;

static NTSTATUS kv_cmpxchg( RTL_SRWLOCK *lock, KV_ENTRY **head, void *key, void *new_val,
                            void *comparand, void **prev_out )
{
    KV_ENTRY *e;

    RtlAcquireSRWLockExclusive( lock );
    for (e = *head; e; e = e->next)
    {
        if (e->key == key)
        {
            if (prev_out) *prev_out = e->value;
            if (e->value == comparand) e->value = new_val;
            RtlReleaseSRWLockExclusive( lock );
            return STATUS_SUCCESS;
        }
    }
    if (prev_out) *prev_out = NULL;
    if (!comparand)
    {
        e = RtlAllocateHeap( GetProcessHeap(), 0, sizeof(*e) );
        if (!e)
        {
            RtlReleaseSRWLockExclusive( lock );
            return STATUS_NO_MEMORY;
        }
        e->key = key;
        e->value = new_val;
        e->next = *head;
        *head = e;
    }
    RtlReleaseSRWLockExclusive( lock );
    return STATUS_SUCCESS;
}

static NTSTATUS kv_query( RTL_SRWLOCK *lock, KV_ENTRY *head, void *key, void **val_out )
{
    KV_ENTRY *e;

    if (!val_out) return STATUS_INVALID_PARAMETER;
    *val_out = NULL;
    RtlAcquireSRWLockShared( lock );
    for (e = head; e; e = e->next)
    {
        if (e->key == key)
        {
            *val_out = e->value;
            RtlReleaseSRWLockShared( lock );
            return STATUS_SUCCESS;
        }
    }
    RtlReleaseSRWLockShared( lock );
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

static NTSTATUS kv_remove( RTL_SRWLOCK *lock, KV_ENTRY **head, void *key, void **prev_out )
{
    KV_ENTRY **pp;

    if (prev_out) *prev_out = NULL;
    RtlAcquireSRWLockExclusive( lock );
    for (pp = head; *pp; pp = &(*pp)->next)
    {
        if ((*pp)->key == key)
        {
            KV_ENTRY *e = *pp;
            *pp = e->next;
            if (prev_out) *prev_out = e->value;
            RtlFreeHeap( GetProcessHeap(), 0, e );
            RtlReleaseSRWLockExclusive( lock );
            return STATUS_SUCCESS;
        }
    }
    RtlReleaseSRWLockExclusive( lock );
    return STATUS_OBJECT_NAME_NOT_FOUND;
}

NTSTATUS WINAPI RtlCompareExchangePointerMapping( void *key, void *new_val, void **prev_out, void *comparand )
{
    return kv_cmpxchg( &ptr_map_lock, &ptr_map_head, key, new_val, comparand, prev_out );
}

NTSTATUS WINAPI RtlQueryPointerMapping( void *key, void **val_out )
{
    return kv_query( &ptr_map_lock, ptr_map_head, key, val_out );
}

NTSTATUS WINAPI RtlRemovePointerMapping( void *key, void **prev_out )
{
    return kv_remove( &ptr_map_lock, &ptr_map_head, key, prev_out );
}

NTSTATUS WINAPI RtlCompareExchangePropertyStore( void *key, void *new_val, void **prev_out, void *comparand )
{
    return kv_cmpxchg( &prop_store_lock, &prop_store_head, key, new_val, comparand, prev_out );
}

NTSTATUS WINAPI RtlQueryPropertyStore( void *key, void **val_out )
{
    return kv_query( &prop_store_lock, prop_store_head, key, val_out );
}

NTSTATUS WINAPI RtlRemovePropertyStore( void *key, void **prev_out )
{
    return kv_remove( &prop_store_lock, &prop_store_head, key, prev_out );
}

/* =====================================================================
 * User-Mode Scheduling (UMS, x64-only)
 * ===================================================================== */

#ifdef _WIN64
NTSTATUS WINAPI RtlCreateUmsCompletionList( void **list )
{
    if (list) *list = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlDeleteUmsCompletionList( void *list )
{
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlDequeueUmsCompletionListItems( void *list, ULONG timeout, void **item_list )
{
    if (item_list) *item_list = NULL;
    return STATUS_NOT_SUPPORTED;
}

void * WINAPI RtlGetNextUmsListItem( void *item )
{
    return NULL;
}

NTSTATUS WINAPI RtlGetUmsCompletionListEvent( void *list, HANDLE *event )
{
    if (event) *event = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlCreateUmsThreadContext( void **ctx )
{
    if (ctx) *ctx = NULL;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlDeleteUmsThreadContext( void *ctx )
{
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlEnterUmsSchedulingMode( void *startup_info )
{
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlExecuteUmsThread( void *ctx )
{
    return STATUS_NOT_SUPPORTED;
}

void * WINAPI RtlGetCurrentUmsThread( void )
{
    return NULL;
}

NTSTATUS WINAPI RtlQueryUmsThreadInformation( void *ctx, ULONG info_class, void *buf, ULONG len, ULONG *ret_len )
{
    if (ret_len) *ret_len = 0;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlSetUmsThreadInformation( void *ctx, ULONG info_class, void *buf, ULONG len )
{
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI RtlUmsThreadYield( void *param )
{
    return STATUS_NOT_SUPPORTED;
}
#endif
