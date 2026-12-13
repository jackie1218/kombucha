/*
 * NtDll Windows Notification Facility (WNF) functions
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
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(ntdll);

static volatile LONG wnf_serialization_group = 1;

typedef struct _WNF_ENTRY
{
    struct _WNF_ENTRY *next;
    ULONGLONG state_name;
    ULONG change_stamp;
    ULONG data_size;
    BYTE *data;
} WNF_ENTRY;

typedef struct _WNF_SUBSCRIPTION
{
    ULONGLONG state_name;
    void *callback;
    void *context;
    ULONG flags;
} WNF_SUBSCRIPTION;

static RTL_SRWLOCK wnf_lock = RTL_SRWLOCK_INIT;
static WNF_ENTRY *wnf_entries = NULL;

static WNF_ENTRY *wnf_find_entry( ULONGLONG state_name )
{
    WNF_ENTRY *e;
    for (e = wnf_entries; e; e = e->next)
        if (e->state_name == state_name) return e;
    return NULL;
}

NTSTATUS WINAPI RtlTestAndPublishWnfStateData( ULONGLONG state_name, const GUID *type_id,
                                               const void *buffer, ULONG length,
                                               const void *explicit_scope, ULONG matching_stamp );

/***********************************************************************
 *      RtlAllocateWnfSerializationGroup   (NTDLL.@)
 */
ULONG WINAPI RtlAllocateWnfSerializationGroup( void )
{
    return (ULONG)InterlockedIncrement( &wnf_serialization_group );
}

/***********************************************************************
 *      RtlPublishWnfStateData   (NTDLL.@)
 */
NTSTATUS WINAPI RtlPublishWnfStateData( ULONGLONG state_name, const GUID *type_id,
                                        const void *buffer, ULONG length,
                                        const void *explicit_scope )
{
    return RtlTestAndPublishWnfStateData( state_name, type_id, buffer, length, explicit_scope, 0 );
}

/***********************************************************************
 *      RtlTestAndPublishWnfStateData   (NTDLL.@)
 */
NTSTATUS WINAPI RtlTestAndPublishWnfStateData( ULONGLONG state_name, const GUID *type_id,
                                               const void *buffer, ULONG length,
                                               const void *explicit_scope, ULONG matching_stamp )
{
    WNF_ENTRY *entry;
    BYTE *copy = NULL;

    TRACE( "(%I64x, %s, %p, %lu, %p, %lu)\n", state_name, debugstr_guid(type_id),
           buffer, length, explicit_scope, matching_stamp );

    if (length && !buffer) return STATUS_INVALID_PARAMETER;
    if (length)
    {
        copy = RtlAllocateHeap( GetProcessHeap(), 0, length );
        if (!copy) return STATUS_NO_MEMORY;
        memcpy( copy, buffer, length );
    }

    RtlAcquireSRWLockExclusive( &wnf_lock );
    entry = wnf_find_entry( state_name );
    if (entry && matching_stamp && entry->change_stamp != matching_stamp)
    {
        RtlReleaseSRWLockExclusive( &wnf_lock );
        RtlFreeHeap( GetProcessHeap(), 0, copy );
        return STATUS_UNSUCCESSFUL;
    }

    if (!entry)
    {
        entry = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*entry) );
        if (!entry)
        {
            RtlReleaseSRWLockExclusive( &wnf_lock );
            RtlFreeHeap( GetProcessHeap(), 0, copy );
            return STATUS_NO_MEMORY;
        }
        entry->state_name = state_name;
        entry->next = wnf_entries;
        wnf_entries = entry;
    }
    else
    {
        RtlFreeHeap( GetProcessHeap(), 0, entry->data );
    }

    entry->data = copy;
    entry->data_size = length;
    entry->change_stamp++;
    RtlReleaseSRWLockExclusive( &wnf_lock );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryWnfStateDataWithExplicitScope   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryWnfStateDataWithExplicitScope( ULONGLONG state_name, const GUID *type_id,
                                                       const void *explicit_scope, ULONG *change_stamp,
                                                       void *buffer, ULONG *buffer_size )
{
    WNF_ENTRY *entry;

    TRACE( "(%I64x, %s, %p, %p, %p, %p)\n", state_name, debugstr_guid(type_id),
           explicit_scope, change_stamp, buffer, buffer_size );

    if (!change_stamp || !buffer_size) return STATUS_INVALID_PARAMETER;

    RtlAcquireSRWLockShared( &wnf_lock );
    entry = wnf_find_entry( state_name );
    if (!entry)
    {
        RtlReleaseSRWLockShared( &wnf_lock );
        *change_stamp = 0;
        *buffer_size = 0;
        return STATUS_SUCCESS;
    }

    *change_stamp = entry->change_stamp;
    if (*buffer_size < entry->data_size)
    {
        *buffer_size = entry->data_size;
        RtlReleaseSRWLockShared( &wnf_lock );
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (entry->data_size && buffer)
        memcpy( buffer, entry->data, entry->data_size );
    *buffer_size = entry->data_size;
    RtlReleaseSRWLockShared( &wnf_lock );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryWnfStateData   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryWnfStateData( ULONGLONG state_name, const GUID *type_id,
                                      ULONG *change_stamp, void *buffer, ULONG *buffer_size )
{
    return RtlQueryWnfStateDataWithExplicitScope( state_name, type_id, NULL, change_stamp, buffer, buffer_size );
}

/***********************************************************************
 *      RtlSubscribeWnfStateChangeNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlSubscribeWnfStateChangeNotification( void **subscription, ULONGLONG state_name,
                                                        ULONG change_stamp, void *callback,
                                                        void *context, const GUID *type_id,
                                                        ULONG serialization_group, ULONG flags )
{
    WNF_SUBSCRIPTION *sub;

    TRACE( "(%p, %I64x, %lu, %p, %p, %s, %lu, %#lx)\n", subscription, state_name, change_stamp,
           callback, context, debugstr_guid(type_id), serialization_group, flags );

    if (!subscription || !callback) return STATUS_INVALID_PARAMETER;

    sub = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub) );
    if (!sub) return STATUS_NO_MEMORY;

    sub->state_name = state_name;
    sub->callback = callback;
    sub->context = context;
    sub->flags = flags;
    *subscription = sub;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlUnsubscribeWnfStateChangeNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlUnsubscribeWnfStateChangeNotification( void *subscription )
{
    TRACE( "(%p)\n", subscription );
    if (subscription) RtlFreeHeap( GetProcessHeap(), 0, subscription );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlUnsubscribeWnfNotificationWaitForCompletion   (NTDLL.@)
 */
NTSTATUS WINAPI RtlUnsubscribeWnfNotificationWaitForCompletion( void *subscription )
{
    return RtlUnsubscribeWnfStateChangeNotification( subscription );
}

/***********************************************************************
 *      RtlUnsubscribeWnfNotificationWithCompletionCallback   (NTDLL.@)
 */
NTSTATUS WINAPI RtlUnsubscribeWnfNotificationWithCompletionCallback( void *subscription,
                                                                     void (WINAPI *callback)(void *),
                                                                     void *context )
{
    TRACE( "(%p, %p, %p)\n", subscription, callback, context );
    if (subscription) RtlFreeHeap( GetProcessHeap(), 0, subscription );
    if (callback) callback( context );
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlQueryWnfMetaNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlQueryWnfMetaNotification( void *subscription, void *reserved,
                                             ULONGLONG state_name, ULONG *info )
{
    TRACE( "(%p, %p, %I64x, %p)\n", subscription, reserved, state_name, info );
    if (info) *info = 0;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlRegisterForWnfMetaNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlRegisterForWnfMetaNotification( void **subscription, void *callback,
                                                   ULONG flags, ULONGLONG state_name,
                                                   void *context )
{
    WNF_SUBSCRIPTION *sub;

    TRACE( "(%p, %p, %#lx, %I64x, %p)\n", subscription, callback, flags, state_name, context );

    if (!subscription) return STATUS_INVALID_PARAMETER;
    *subscription = NULL;
    if (!flags || (flags & 0x11)) return STATUS_INVALID_PARAMETER;

    sub = RtlAllocateHeap( GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub) );
    if (!sub) return STATUS_NO_MEMORY;
    sub->state_name = state_name;
    sub->callback = callback;
    sub->context = context;
    sub->flags = flags;
    *subscription = sub;
    return STATUS_SUCCESS;
}

/***********************************************************************
 *      RtlWaitForWnfMetaNotification   (NTDLL.@)
 */
NTSTATUS WINAPI RtlWaitForWnfMetaNotification( void *subscription, void *reserved,
                                               ULONG flags, ULONGLONG state_name,
                                               const LARGE_INTEGER *timeout )
{
    TRACE( "(%p, %p, %#lx, %I64x, %p)\n", subscription, reserved, flags, state_name, timeout );
    return STATUS_TIMEOUT;
}

/***********************************************************************
 *      RtlWnfDllUnloadCallback   (NTDLL.@)
 */
NTSTATUS WINAPI RtlWnfDllUnloadCallback( HMODULE module )
{
    TRACE( "(%p)\n", module );
    return LdrUnloadDll( module );
}
